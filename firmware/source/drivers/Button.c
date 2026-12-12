/*****************************************************************************
  @file     Button.c
  @brief    Driver de pulsadores con antirrebote y deteccion de pulsacion larga
  @author   jtori
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include "Button.h"
#include "tasks.h"
#include "os_time.h"
#include <os.h>
#include <stddef.h>

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define BUTTON_TASK_Q_SIZE	8u
#define BUTTON_FILTER_MS	1u		// filtro digital del puerto

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
typedef struct
{
	pin_t pin;
	bool activeHigh;
	button_callback_t buttonCallback;
} Button;

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/
static Button buttonArray[BUTTON_MAX_COUNT];
static uint16_t buttonCounter = 0;

static OS_TCB buttonTCB;
static CPU_STK buttonStk[TASK_BUTTON_STK_SIZE];

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
static void ButtonISR(void* user_data);
static void ButtonArm(uint16_t buttonId);
static bool DebouncedLevel(uint16_t buttonId);
static void HandlePress(uint16_t buttonId);
static void ButtonTask(void *p_arg);

/*******************************************************************************
 *                             FUNCIONES GLOBALES
 ******************************************************************************/

uint16_t NewButton(pin_t pin, bool activeHigh, button_callback_t buttonCallback)
{
	OS_ERR err;

	if (buttonCounter >= BUTTON_MAX_COUNT)
	{
		return BUTTON_MAX_COUNT;	// no hay lugar: id invalido
	}
	if (buttonCounter == 0u)
	{
		OSTaskCreate(&buttonTCB, "Button", ButtonTask, NULL, TASK_BUTTON_PRIO,
					 buttonStk, TASK_STK_LIMIT(TASK_BUTTON_STK_SIZE), TASK_BUTTON_STK_SIZE,
					 BUTTON_TASK_Q_SIZE, 0u, NULL, OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &err);
	}

	const uint16_t buttonId = buttonCounter++;
	Button* pButton = &buttonArray[buttonId];
	pButton->pin = pin;
	pButton->activeHigh = activeHigh;
	pButton->buttonCallback = buttonCallback;

	gpioMode(pin, activeHigh ? INPUT_PULLDOWN : INPUT_PULLUP);
	gpioDigitalFilter(pin, BUTTON_FILTER_MS);
	ButtonArm(buttonId);

	return buttonId;
}

bool ButtonIsPressed(uint16_t buttonId)
{
	const Button* pButton = &buttonArray[buttonId];
	return gpioRead(pButton->pin) == pButton->activeHigh;
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

/*
 * Contexto de ISR: un solo aviso por rafaga de rebotes. La interrupcion queda
 * deshabilitada hasta que la tarea termina el antirrebote y la vuelve a armar.
 */
static void ButtonISR(void* user_data)
{
	OS_ERR err;
	uint16_t buttonId = (uint16_t)(uintptr_t)user_data;
	gpioSetupISR(buttonArray[buttonId].pin, NO_INT, NULL, NULL);
	OSTaskQPost(&buttonTCB, user_data, 0u, OS_OPT_POST_FIFO, &err);
}

static void ButtonArm(uint16_t buttonId)
{
	gpioSetupISR(buttonArray[buttonId].pin, FLAG_INT_EDGE, ButtonISR, (void*)(uintptr_t)buttonId);
}

/*
 * Espera a que pase el rebote, rearma la interrupcion y devuelve el nivel.
 * Leer el pin despues de rearmar evita perder un cambio que ocurra justo
 * entre la lectura y el rearme.
 */
static bool DebouncedLevel(uint16_t buttonId)
{
	OS_ERR err;
	OSTimeDly(MS_TO_TICKS(BUTTON_DEBOUNCE_MS), OS_OPT_TIME_DLY, &err);
	ButtonArm(buttonId);
	return ButtonIsPressed(buttonId);
}

static void ButtonTask(void *p_arg)
{
	OS_ERR err;
	OS_MSG_SIZE size;

	for (;;)
	{
		// bloqueada hasta que la ISR de algun pulsador avise un flanco
		uint16_t buttonId = (uint16_t)(uintptr_t)OSTaskQPend(0u, OS_OPT_PEND_BLOCKING, &size, NULL, &err);
		if ((err == OS_ERR_NONE) && (buttonId < buttonCounter))
		{
			HandlePress(buttonId);
		}
	}
}

// Mide cuanto dura la pulsacion sin polling: espera el soltar o el plazo de la pulsacion larga
static void HandlePress(uint16_t buttonId)
{
	OS_ERR err;
	OS_MSG_SIZE size;
	Button* pButton = &buttonArray[buttonId];

	if (!DebouncedLevel(buttonId))
	{
		return;		// fue un rebote o un soltar suelto
	}

	OS_TICK pressTick = OSTimeGet(&err);
	bool longSent = false;

	for (;;)
	{
		OS_TICK timeout = 0u;	// 0 = esperar para siempre (ya se aviso la pulsacion larga)
		if (!longSent)
		{
			OS_TICK elapsed = OSTimeGet(&err) - pressTick;
			OS_TICK longTicks = MS_TO_TICKS(BUTTON_LONG_HOLD_MS);
			timeout = (elapsed < longTicks) ? (longTicks - elapsed) : 1u;
		}

		uint16_t id = (uint16_t)(uintptr_t)OSTaskQPend(timeout, OS_OPT_PEND_BLOCKING, &size, NULL, &err);

		if (err == OS_ERR_TIMEOUT)
		{
			pButton->buttonCallback(buttonId, BUTTON_LONG_HELD);
			longSent = true;
		}
		else if (err != OS_ERR_NONE)
		{
			continue;
		}
		else if (id != buttonId)
		{
			(void)DebouncedLevel(id);	// otro pulsador mientras tanto: se ignora y se rearma
		}
		else if (!DebouncedLevel(buttonId))
		{
			// se solto
			if (!longSent)
			{
				OS_TICK held = OSTimeGet(&err) - pressTick;
				pButton->buttonCallback(buttonId, (held >= MS_TO_TICKS(BUTTON_HOLD_MS)) ? BUTTON_HELD : BUTTON_PRESSED);
			}
			return;
		}
	}
}
