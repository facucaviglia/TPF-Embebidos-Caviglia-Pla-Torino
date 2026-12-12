/*****************************************************************************
  @file     SerialEncoder.c
  @brief    Refresco continuo de dos 74HC595 en cascada con SPI1 (SR_SPI) + PIT1 + DMA
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "SerialEncoder.h"
#include "board.h"
#include "clock.h"
#include "hardware.h"

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

#define SR_DMA_CH           1u      // los canales 0..3 se pueden disparar con el PIT del mismo numero
#define SR_PIT_CH           1u
#define DMAMUX_ALWAYS_ON    60u     // fuente "always enabled": la cadencia la pone el PIT (TRIG)
#define DMA_SIZE_32BIT      2u

// Comando PUSHR: CTAR0, PCS0 activo durante el frame, sin CONT -> PCS0 sube al final (latch)
#define PUSHR_CMD(data)     (SPI_PUSHR_CTAS(0u) | SPI_PUSHR_PCS(1u) | SPI_PUSHR_TXDATA(data))

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

static volatile uint32_t pushrWords[SR_SLOTS] __attribute__((aligned(16)));

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

void InitSerialEncoder(uint32_t slotPeriodUs)
{
	for (uint8_t i = 0; i < SR_SLOTS; i++)
	{
		pushrWords[i] = PUSHR_CMD(SR_DIGIT(i));     // todo apagado
	}

	SIM->SCGC6 |= SR_SPI_CLOCK_MASK | SIM_SCGC6_PIT_MASK | SIM_SCGC6_DMAMUX_MASK;
	SIM->SCGC7 |= SIM_SCGC7_DMA_MASK;

	gpioSetMux(PIN_SR_LATCH, PORT_MUX_ALT2, false);
	gpioSetMux(PIN_SR_CLK,   PORT_MUX_ALT2, false);
	gpioSetMux(PIN_SR_DATA,  PORT_MUX_ALT2, false);

	/* SPI maestro (SPI1, board.h). No leemos nada, asi que deshabilitamos la FIFO de RX. */
	SR_SPI->MCR = SPI_MCR_MSTR_MASK | SPI_MCR_PCSIS(1u) | SPI_MCR_DIS_RXF_MASK |
				SPI_MCR_CLR_TXF_MASK | SPI_MCR_CLR_RXF_MASK | SPI_MCR_HALT_MASK;

	/* 16 bits, modo 0, MSB primero. SCK = 50 MHz / 2 / 6 = 4.17 MHz.
	   ASC = 8 ciclos (160 ns) entre el ultimo flanco de SCK y la subida del latch. */
	SR_SPI->CTAR[0] = SPI_CTAR_FMSZ(15u) | SPI_CTAR_CPOL(0u) | SPI_CTAR_CPHA(0u) |
					SPI_CTAR_PBR(0u) | SPI_CTAR_BR(2u) |
					SPI_CTAR_PCSSCK(0u) | SPI_CTAR_CSSCK(1u) |
					SPI_CTAR_PASC(0u) | SPI_CTAR_ASC(2u) |
					SPI_CTAR_PDT(0u) | SPI_CTAR_DT(1u);
	SR_SPI->RSER = 0u;
	SR_SPI->SR = 0xFFFFFFFFu;
	SR_SPI->MCR &= ~SPI_MCR_HALT_MASK;

	/* DMA: una palabra de 32 bits por pedido, buffer circular de SR_SLOTS palabras */
	DMAMUX->CHCFG[SR_DMA_CH] = 0u;
	DMA0->TCD[SR_DMA_CH].SADDR = (uint32_t)pushrWords;
	DMA0->TCD[SR_DMA_CH].SOFF = sizeof(uint32_t);
	DMA0->TCD[SR_DMA_CH].ATTR = DMA_ATTR_SSIZE(DMA_SIZE_32BIT) | DMA_ATTR_DSIZE(DMA_SIZE_32BIT);
	DMA0->TCD[SR_DMA_CH].NBYTES_MLNO = sizeof(uint32_t);
	DMA0->TCD[SR_DMA_CH].SLAST = -(int32_t)sizeof(pushrWords);
	DMA0->TCD[SR_DMA_CH].DADDR = (uint32_t)&SR_SPI->PUSHR;
	DMA0->TCD[SR_DMA_CH].DOFF = 0;
	DMA0->TCD[SR_DMA_CH].CITER_ELINKNO = DMA_CITER_ELINKNO_CITER(SR_SLOTS);
	DMA0->TCD[SR_DMA_CH].BITER_ELINKNO = DMA_BITER_ELINKNO_BITER(SR_SLOTS);
	DMA0->TCD[SR_DMA_CH].DLAST_SGA = 0;
	DMA0->TCD[SR_DMA_CH].CSR = 0u;                  // sin interrupciones: corre para siempre
	DMAMUX->CHCFG[SR_DMA_CH] = DMAMUX_CHCFG_ENBL_MASK | DMAMUX_CHCFG_TRIG_MASK |
							   DMAMUX_CHCFG_SOURCE(DMAMUX_ALWAYS_ON);
	DMA0->SERQ = DMA_SERQ_SERQ(SR_DMA_CH);

	/* PIT1: marca el ritmo del multiplexado */
	PIT->MCR = PIT_MCR_FRZ_MASK;                    // habilita el modulo, se congela en debug
	PIT->CHANNEL[SR_PIT_CH].TCTRL = 0u;
	PIT->CHANNEL[SR_PIT_CH].LDVAL = (BUS_CLOCK_HZ / 1000000u) * slotPeriodUs - 1u;
	PIT->CHANNEL[SR_PIT_CH].TCTRL = PIT_TCTRL_TEN_MASK;
}

void WriteSerialSlot(uint8_t slot, uint16_t word)
{
	if (slot < SR_SLOTS)
	{
		pushrWords[slot] = PUSHR_CMD(word);
	}
}
