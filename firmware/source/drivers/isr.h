/*****************************************************************************
  @file     isr.h
  @brief    Prologo/epilogo comun a todas las ISR que usan servicios del RTOS
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _ISR_H_
#define _ISR_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <os.h>
#include "board.h"

/*
 * Toda ISR que postea a un objeto del OS (semaforo, cola, flag) tiene que
 * avisarle al kernel que esta en contexto de interrupcion: OSIntEnter() al
 * entrar y OSIntExit() al salir. OSIntExit() es quien decide si hay que hacer
 * un cambio de contexto a una tarea de mayor prioridad que la ISR desperto.
 *
 * Ademas levantamos PIN_TP_ISR mientras se atiende cualquier ISR para poder
 * medir con el osciloscopio el tiempo total de CPU en interrupciones.
 */

/*******************************************************************************
 *                                 FUNCIONES
 ******************************************************************************/
static inline void ISR_Enter(void)
{
	CPU_SR_ALLOC();
	CPU_CRITICAL_ENTER();
	OSIntEnter();                       // OSIntNestingCtr no es atomico
	CPU_CRITICAL_EXIT();
	gpioSetFast(PIN_TP_ISR);
}

static inline void ISR_Exit(void)
{
	if (OSIntNestingCtr <= 1u)          // solo la ISR mas externa baja el test point
	{
		gpioClearFast(PIN_TP_ISR);
	}
	OSIntExit();
}

#endif // _ISR_H_
