/*****************************************************************************
  @file     WS2812.c
  @brief    Driver de LEDs WS2812B con FTM0 (PWM) + DMA
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "WS2812.h"
#include "board.h"
#include "isr.h"
#include "hardware.h"
#include <os.h>

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

// FTM0 a 50 MHz: 63 cuentas = 1.26 us por bit
#define FTM_MOD             62u
#define DUTY_0              20u     // 0.40 us en alto
#define DUTY_1              40u     // 0.80 us en alto
#define DUTY_RESET          0u

#define CH_OUT              MATRIX_FTM_CH   // FTM0_CH6 -> PTA1 -> DIN (board.h)
#define CH_TRIG             5u      // FTM0_CH5: sin pin, solo genera el pedido de DMA
#define TRIG_COUNT          4u      // el pedido se genera al principio de cada periodo

#define RESET_SLOTS         240u    // 240 x 1.26 us = 302 us de linea en bajo

#define DMA_CH              0u
#define DMAMUX_SRC_FTM0_CH5 25u
#define DMA_SIZE_16BIT      1u

#define BITS_PER_LED        24u
#define BUF_LEN             (WS2812_MAX_LEDS * BITS_PER_LED + RESET_SLOTS)

#define SHOW_TIMEOUT_TICKS  10u     // un frame completo dura ~2.2 ms

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

static uint16_t dutyBuf[BUF_LEN];
static OS_SEM doneSem;

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

void WS2812Init(void)
{
	OS_ERR err;
	OSSemCreate(&doneSem, "WS2812 done", 0u, &err);

	SIM->SCGC6 |= SIM_SCGC6_FTM0_MASK | SIM_SCGC6_DMAMUX_MASK;
	SIM->SCGC7 |= SIM_SCGC7_DMA_MASK;

	/* FTM0: PWM alineado al flanco, la salida arranca en bajo (duty 0) */
	FTM0->MODE = FTM_MODE_WPDIS_MASK;
	FTM0->SC = 0u;
	FTM0->CNTIN = 0u;
	FTM0->CNT = 0u;
	FTM0->MOD = FTM_MOD;
	FTM0->CONTROLS[CH_OUT].CnSC = FTM_CnSC_MSB_MASK | FTM_CnSC_ELSB_MASK;
	FTM0->CONTROLS[CH_OUT].CnV = DUTY_RESET;
	FTM0->CONTROLS[CH_TRIG].CnSC = FTM_CnSC_MSB_MASK | FTM_CnSC_ELSB_MASK |
								   FTM_CnSC_CHIE_MASK | FTM_CnSC_DMA_MASK;
	FTM0->CONTROLS[CH_TRIG].CnV = TRIG_COUNT;
	FTM0->SC = FTM_SC_CLKS(1u) | FTM_SC_PS(0u);

	gpioSetMux(PIN_MATRIX_DIN, MATRIX_DIN_MUX, true);

	/* DMA: buffer de duties -> CnV del canal de salida, un halfword por pedido */
	DMA0->CERQ = DMA_CERQ_CERQ(DMA_CH);
	DMAMUX->CHCFG[DMA_CH] = 0u;
	DMA0->TCD[DMA_CH].SOFF = sizeof(uint16_t);
	DMA0->TCD[DMA_CH].ATTR = DMA_ATTR_SSIZE(DMA_SIZE_16BIT) | DMA_ATTR_DSIZE(DMA_SIZE_16BIT);
	DMA0->TCD[DMA_CH].NBYTES_MLNO = sizeof(uint16_t);
	DMA0->TCD[DMA_CH].DADDR = (uint32_t)&FTM0->CONTROLS[CH_OUT].CnV;
	DMA0->TCD[DMA_CH].DOFF = 0;
	DMA0->TCD[DMA_CH].DLAST_SGA = 0;
	DMAMUX->CHCFG[DMA_CH] = DMAMUX_CHCFG_ENBL_MASK | DMAMUX_CHCFG_SOURCE(DMAMUX_SRC_FTM0_CH5);

	NVIC_ClearPendingIRQ(DMA0_IRQn);
	NVIC_EnableIRQ(DMA0_IRQn);
}

bool WS2812Show(const rgb_t *pixels, uint16_t count)
{
	OS_ERR err;

	if (count > WS2812_MAX_LEDS)
	{
		count = WS2812_MAX_LEDS;
	}

	/* Codificacion: orden G, R, B y cada byte con el MSB primero */
	uint16_t *p = dutyBuf;
	for (uint16_t i = 0; i < count; i++)
	{
		uint32_t grb = ((uint32_t)pixels[i].g << 16) | ((uint32_t)pixels[i].r << 8) | pixels[i].b;
		for (int8_t bit = BITS_PER_LED - 1; bit >= 0; bit--)
		{
			*p++ = (grb & (1u << bit)) ? DUTY_1 : DUTY_0;
		}
	}
	for (uint16_t i = 0; i < RESET_SLOTS; i++)
	{
		*p++ = DUTY_RESET;
	}
	uint16_t len = (uint16_t)(p - dutyBuf);

	DMA0->TCD[DMA_CH].SADDR = (uint32_t)dutyBuf;
	DMA0->TCD[DMA_CH].SLAST = -(int32_t)(len * sizeof(uint16_t));
	DMA0->TCD[DMA_CH].CITER_ELINKNO = DMA_CITER_ELINKNO_CITER(len);
	DMA0->TCD[DMA_CH].BITER_ELINKNO = DMA_BITER_ELINKNO_BITER(len);
	// DREQ: al terminar el major loop se deshabilita solo el pedido de DMA
	DMA0->TCD[DMA_CH].CSR = DMA_CSR_DREQ_MASK | DMA_CSR_INTMAJOR_MASK;

	/* Descartamos un pedido viejo del canal de disparo: si no, el primer
	   dato se escribiria dos veces en el mismo periodo y se perderia un bit */
	(void)FTM0->CONTROLS[CH_TRIG].CnSC;
	FTM0->CONTROLS[CH_TRIG].CnSC &= ~FTM_CnSC_CHF_MASK;

	OSSemSet(&doneSem, 0u, &err);
	DMA0->SERQ = DMA_SERQ_SERQ(DMA_CH);

	OSSemPend(&doneSem, SHOW_TIMEOUT_TICKS, OS_OPT_PEND_BLOCKING, NULL, &err);
	if (err != OS_ERR_NONE)
	{
		DMA0->CERQ = DMA_CERQ_CERQ(DMA_CH);
		FTM0->CONTROLS[CH_OUT].CnV = DUTY_RESET;
		return false;
	}
	return true;
}

/*******************************************************************************
 *******************************************************************************
						INTERRUPT SERVICE ROUTINES
 *******************************************************************************
 ******************************************************************************/

void DMA0_IRQHandler(void)
{
	OS_ERR err;
	ISR_Enter();
	DMA0->CINT = DMA_CINT_CINT(DMA_CH);
	OSSemPost(&doneSem, OS_OPT_POST_1, &err);
	ISR_Exit();
}
