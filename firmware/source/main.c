/*****************************************************************************
  @file     main.c
  @brief    TPF Sistemas Embebidos - Control de acceso con uC/OS-III
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "hardware.h"
#include <os.h>
#include <stddef.h>
#include "tasks.h"
#include "drivers/board.h"
#include "drivers/Display.h"
#include "services/MatrixView.h"
#include "services/Storage.h"
#include "app/App.h"

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

static OS_TCB startTCB;
static CPU_STK startStk[TASK_START_STK_SIZE];

/*******************************************************************************
 *                                  PROTOTIPOS
 ******************************************************************************/

static void startTask(void *p_arg);
static void taskSwitchHook(void);

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

int main(void)
{
	OS_ERR err;

	hw_Init();

	OSInit(&err);

	OSTaskCreate(&startTCB, "Start", startTask, NULL, TASK_START_PRIO,
				 startStk, TASK_STK_LIMIT(TASK_START_STK_SIZE), TASK_START_STK_SIZE,
				 0u, 0u, NULL, OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &err);

	OSStart(&err);

	for (;;) { }    // no se llega nunca
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

static void startTask(void *p_arg)
{
	OS_ERR err;

	CPU_Init();
	OS_CPU_SysTickInit(SystemCoreClock / (uint32_t)OSCfg_TickRate_Hz);

	// Mide la capacidad de la CPU con solo esta tarea corriendo: va antes de crear las demas
	OSStatTaskCPUUsageInit(&err);

#ifdef CPU_CFG_INT_DIS_MEAS_EN
	CPU_IntDisMeasMaxCurReset();
#endif

	// Test points: TP_ISR lo manejan las ISR, TP_IDLE el hook de cambio de contexto
	gpioMode(PIN_TP_ISR, OUTPUT);
	gpioMode(PIN_TP_IDLE, OUTPUT);
	gpioWrite(PIN_TP_ISR, LOW);
	gpioWrite(PIN_TP_IDLE, LOW);
	{
		CPU_SR_ALLOC();
		CPU_CRITICAL_ENTER();
		OS_AppTaskSwHookPtr = taskSwitchHook;
		CPU_CRITICAL_EXIT();
	}

	/* Prioridades de interrupcion (0 = mas urgente). El port de uC/OS-III usa
	   PRIMASK para las secciones criticas, asi que cualquier nivel puede usar el OS.
	   La lectora de tarjetas va primero: no puede perder flancos de CLOCK. El encoder
	   tiene la misma prioridad (su ISR es corta: no la demora). */
	NVIC_SetPriority(PORTC_IRQn, 0u);   // lector de tarjetas
	NVIC_SetPriority(PORTA_IRQn, 0u);   // encoder
	NVIC_SetPriority(PORTE_IRQn, 2u);   // deteccion de la matriz
	NVIC_SetPriority(DMA0_IRQn, 2u);    // fin de frame WS2812
	NVIC_SetPriority(FTFE_IRQn, 3u);    // fin de comando de flash

	// Orden: primero los servicios que usan las demas tareas
	DisplayInit();
	StorageInit();
	MatrixViewInit();
	App_Init();

	// Las tareas creadas empiezan a correr recien cuando esta se borra (tiene mas prioridad)
	OSTaskDel(NULL, &err);
}

/*
 * Se llama en cada cambio de contexto (desde PendSV, con interrupciones
 * deshabilitadas). PIN_TP_IDLE queda en alto mientras corre la Idle Task:
 * con el osciloscopio, 100% - duty = uso de CPU.
 */
static void taskSwitchHook(void)
{
	if (OSTCBHighRdyPtr == &OSIdleTaskTCB)
	{
		gpioSetFast(PIN_TP_IDLE);
	}
	else
	{
		gpioClearFast(PIN_TP_IDLE);
	}
}
