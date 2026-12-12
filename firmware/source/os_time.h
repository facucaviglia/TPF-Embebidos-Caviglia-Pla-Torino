/*****************************************************************************
  @file     os_time.h
  @brief    Conversion de milisegundos a ticks del OS y de su tarea de timers
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _OS_TIME_H_
#define _OS_TIME_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <os.h>
#include <os_cfg_app.h>

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
// Redondea hacia arriba para que un plazo nunca sea menor al pedido
#define MS_TO_TICKS(ms)     ((OS_TICK)(((uint32_t)(ms) * OS_CFG_TICK_RATE_HZ + 999u) / 1000u))
#define TICKS_TO_MS(t)      ((uint32_t)(t) * 1000u / OS_CFG_TICK_RATE_HZ)

// Los OS_TMR cuentan en ticks de la tarea de timers (OS_CFG_TMR_TASK_RATE_HZ)
#define MS_TO_TMR(ms)       ((OS_TICK)((uint32_t)(ms) * OS_CFG_TMR_TASK_RATE_HZ / 1000u))

#endif // _OS_TIME_H_
