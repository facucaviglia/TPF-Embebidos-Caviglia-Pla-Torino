/*
 * system.c
 *
 *  Created on: May 1, 2015
 *      Author: Juan Pablo VEGA - Laboratorio de Microprocesadores
 */

#include "hardware.h"

#define XTAL_SC_BITS  ((((BOARD_XTAL_LOAD_PF) & 16) ? OSC_CR_SC16P_MASK : 0U) | \
                       (((BOARD_XTAL_LOAD_PF) & 8)  ? OSC_CR_SC8P_MASK  : 0U) | \
                       (((BOARD_XTAL_LOAD_PF) & 4)  ? OSC_CR_SC4P_MASK  : 0U) | \
                       (((BOARD_XTAL_LOAD_PF) & 2)  ? OSC_CR_SC2P_MASK  : 0U))
#define XTAL_TIMEOUT  600000U   /* ~150 ms a la frecuencia de arranque (FEI, ~21 MHz) */

static bool clockInternal = false;

bool hw_ClockIsInternal (void)
{
	return clockInternal;
}

void hw_Init (void)
{
	SCB->CPACR |= ((3UL << 10*2) | (3UL << 11*2)); /* set CP10, CP11 for Full Access to the FPU*/

	WDOG->UNLOCK  = WDOG_UNLOCK_WDOGUNLOCK(0xC520); /* Key 1 */
	WDOG->UNLOCK  = WDOG_UNLOCK_WDOGUNLOCK(0xD928); /* Key 2 */
	WDOG->STCTRLH = WDOG_STCTRLH_ALLOWUPDATE_MASK | WDOG_STCTRLH_CLKSRC_MASK | 0x0100U; /* Disable WDOG */

	PMC->REGSC |= PMC_REGSC_ACKISO_MASK; /* Release hold with ACKISO:  Only has an effect if recovering from VLLSx.*/

	SIM->CLKDIV1 = SIM_CLKDIV1_OUTDIV1(0x00) | SIM_CLKDIV1_OUTDIV2(0x01) | SIM_CLKDIV1_OUTDIV3(0x01) | SIM_CLKDIV1_OUTDIV4(0x03); /* Core-System = 100MHz, Bus = 50MHz, FlexBus = 50MHz, Flash = 25MHz */
	SIM->SOPT1 |= SIM_SOPT1_OSC32KSEL(0x03); /* Set 32 kHz clock source (ERCLK32K) */
	SIM->SOPT2 = SIM_SOPT2_PLLFLLSEL_MASK; /* Set high frequency clock source (PLL) */
	SIM->SCGC5 |= SIM_SCGC5_PORTA_MASK | SIM_SCGC5_PORTB_MASK | SIM_SCGC5_PORTC_MASK | SIM_SCGC5_PORTD_MASK | SIM_SCGC5_PORTE_MASK; /* All PORTs enabled */

	MCG->SC = MCG_SC_FCRDIV(0x02); /* Fast clock internal reference divider */

#if (BOARD_CLOCK_SOURCE == BOARD_CLOCK_EXT_50MHZ)
	/* Reloj externo de 50 MHz en EXTAL0 (FRDM-K64F): configuracion original de la catedra */
	MCG->C2 = MCG_C2_RANGE(0x02); /* High frequency range external reference selection */

	OSC->CR = OSC_CR_ERCLKEN_MASK; /* Set external reference clock (OSCERCLK) */

	MCG->C7 = MCG_C7_OSCSEL(0x00); /* Set FLL external reference clock (OSCCLK0) */
	MCG->C1 = MCG_C1_CLKS(0x02) | MCG_C1_FRDIV(0x07); /* Set external reference as source, FLL external reference divider (PBE mode) */
	while((MCG->S & MCG_S_IREFST_MASK) != 0x00U); /* Check external reference validation */
	MCG->C5 = MCG_C5_PRDIV0(0x0F); /* Set PLL divider while PLL turned off */
	MCG->C6 = MCG_C6_PLLS_MASK | MCG_C6_VDIV0(0x08); /* Set PLL multiplier and PLL select */
#else
	/* Cristal de 16 MHz soldado en el modulo breakout, pegado a los pines 50/51 del micro.
	   - Alta ganancia (HGO): arranca con mas margen y es menos sensible al ruido.
	   - Capacitores de carga internos (BOARD_XTAL_LOAD_PF), por si C13/C14 del modulo estan vacios.
	   - Si el cristal no arranca, se pasa al oscilador interno de 48 MHz (IRC48M) con el mismo PLL:
	     las frecuencias quedan iguales y la App avisa en el display. La placa nunca queda colgada. */
	OSC->CR = OSC_CR_ERCLKEN_MASK | XTAL_SC_BITS; /* OSCERCLK + capacitores internos */
	MCG->C2 = MCG_C2_RANGE(0x02) | MCG_C2_HGO_MASK | MCG_C2_EREFS_MASK; /* Cristal 8-32 MHz, alta ganancia */
	MCG->C7 = MCG_C7_OSCSEL(0x00); /* Referencia externa = OSC0 (se cambia en FEI, antes de usarla) */

	uint32_t timeout = XTAL_TIMEOUT;
	while(((MCG->S & MCG_S_OSCINIT0_MASK) == 0x00U) && (--timeout != 0U)); /* Esperar al cristal */

	if (timeout != 0U)
	{
		MCG->C1 = MCG_C1_CLKS(0x02) | MCG_C1_FRDIV(0x04); /* FBE: 16 MHz / 512 = 31.25 kHz de referencia del FLL */
		MCG->C5 = MCG_C5_PRDIV0(0x07); /* 16 MHz / 8 = 2 MHz de referencia del PLL */
	}
	else
	{
		clockInternal = true;
		OSC->CR = 0U; /* Sin cristal: se apaga el oscilador */
		MCG->C2 = MCG_C2_RANGE(0x02);
		MCG->C7 = MCG_C7_OSCSEL(0x02); /* Referencia externa = IRC48M */
		MCG->C1 = MCG_C1_CLKS(0x02) | MCG_C1_FRDIV(0x07); /* FBE: 48 MHz / 1536 = 31.25 kHz */
		MCG->C5 = MCG_C5_PRDIV0(0x17); /* 48 MHz / 24 = 2 MHz de referencia del PLL */
	}
	while((MCG->S & MCG_S_IREFST_MASK) != 0x00U); /* Check external reference validation */
	while((MCG->S & MCG_S_CLKST_MASK) != 0x08U); /* Referencia externa seleccionada */
	MCG->C6 = MCG_C6_PLLS_MASK | MCG_C6_VDIV0(0x1A); /* 2 MHz x 50 = 100 MHz */
#endif
	while((MCG->S & MCG_S_LOCK0_MASK) == 0x00U); /* Wait until PLL is locked*/
	MCG->C1 &= ~MCG_C1_CLKS_MASK;
	while((MCG->S & MCG_S_CLKST_MASK) != 0x0CU); /* Wait until output of the PLL is selected */

	/* SystemCoreClockUpdate() asume CPU_XTAL_CLK_HZ = 50 MHz: cargamos el valor real */
	SystemCoreClock = __CORE_CLOCK__;

#if 0
	static PORT_Type* const portBaseList[FSL_FEATURE_SOC_PORT_COUNT] = PORT_BASE_PTRS;

	int i;
	for (i=0 ; i<FSL_FEATURE_SOC_PORT_COUNT ; ++i)
		portBaseList[i]->ISFR = PORT_ISFR_ISF_MASK;
#endif

}
