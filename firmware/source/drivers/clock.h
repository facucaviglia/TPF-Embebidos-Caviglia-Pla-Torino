/*****************************************************************************
  @file     clock.h
  @brief    Frecuencias de reloj que deja configuradas hw_Init()
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _CLOCK_H_
#define _CLOCK_H_

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
/*
 * hw_Init() (SDK/startup/hardware.c) arranca el PLL a partir del cristal de
 * 16 MHz de la placa (o del reloj externo de 50 MHz de la FRDM, segun
 * BOARD_CLOCK_SOURCE en hardware.h): core/system = 100 MHz, bus = 50 MHz, flash = 25 MHz.
 * FTM, PIT y SPI usan el reloj de bus.
 */
#define CORE_CLOCK_HZ   100000000u
#define BUS_CLOCK_HZ    50000000u

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
#include <stdbool.h>
// true si el cristal no arranco y se usa el oscilador interno (hardware.c)
bool hw_ClockIsInternal(void);

#endif // _CLOCK_H_
