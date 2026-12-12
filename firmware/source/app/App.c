/*****************************************************************************
  @file     App.c
  @brief    Thread principal: control de acceso del TP1 sobre uC/OS-III
  @author   Group 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*
 * Es la App del TP1 con la misma interfaz de usuario:
 *   - girar a la derecha: siguiente numero; a la izquierda: el anterior. A la
 *     izquierda estando en 0 se vuelve al digito anterior para corregirlo.
 *   - click: acepta el digito y pasa al siguiente.
 *   - mantener entre 1 y 3 s: confirma el ID o el PIN (cuenta el digito que se ve).
 *   - mantener mas de 3 s: menu de usuario (Cancel / Brillo / Volver).
 *   - pasar la tarjeta: carga el ID.
 *   - PIN oculto con '-'; PIN incorrecto: "invalid pin" y LED rojo durante 3 s.
 *   - PIN correcto: "open" y LED verde (pestillo) durante 5 s.
 *
 * Lo que cambia es como se entera de las cosas: en el TP1 App_Run() se llamaba en
 * un loop infinito y cada estado le preguntaba a los drivers si habia algo nuevo.
 * Aca la tarea queda bloqueada en su cola de eventos (OSQPend) y solo se despierta
 * cuando un driver le manda algo; los plazos (cooldown, inactividad) se resuelven
 * con el timeout del mismo OSQPend. No hay polling.
 *
 * Lo que agrega el TPF: piso de cada usuario y ocupacion en la matriz (thread de
 * visualizacion), 3 intentos de PIN, cambio de PIN, menu de administrador (MASTER)
 * con alta, baja, reset, brillo de la matriz y uso de CPU, y persistencia en flash.
 */

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#include "App.h"
#include "StateMachine.h"
#include "Segurity.h"
#include "config.h"
#include "tasks.h"
#include "os_time.h"
#include "drivers/board.h"
#include "drivers/clock.h"
#include "drivers/encoder.h"
#include "drivers/Button.h"
#include "drivers/Display.h"
#include "drivers/MagneticStrip.h"
#include "services/MatrixView.h"
#include "services/Storage.h"

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define APP_Q_SIZE 16u
#define MAX_STRING_LENGTH 16
#define NO_NUM '\0'				// currentNum: todavia no se eligio el digito (cursor '_')
#define MENU_ITEMS(m) ((uint8_t)(sizeof(m) / sizeof((m)[0])))

/*******************************************************************************
 *                                ENUMERACIONES
 ******************************************************************************/
enum UserMenuStates
{
	CANCEL,
	BRIGHTNESS,
	BACK,
	CHANGE_PIN		// solo si el usuario ya ingreso su PIN (menu abierto con el pestillo)
};

enum AdminMenuStates
{
	ADM_ADD,
	ADM_DELETE,
	ADM_RESET,
	ADM_MATRIX,
	ADM_BRIGHTNESS,
	ADM_CPU,
	ADM_EXIT
};

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/
static StateMachine stateMachine;

// Igual que en el TP1: el ID validado, lo que se esta ingresando y el digito actual
static char id_string[MAX_STRING_LENGTH];
static char input_string[MAX_STRING_LENGTH];
static char card_string[MAX_STRING_LENGTH];
static char new_id_string[MAX_STRING_LENGTH];
static int currentDigit;		// digitos ya aceptados
static char currentNum;			// digito que se esta eligiendo ('0'..'9') o NO_NUM
static int maxDigits;
static bool hiddenInput;		// PIN: los digitos aceptados se muestran como '-'

static const char* const userMenuText[] = { "Cancel", "Brillo", "Volver", "PIn" };
static const char* const adminMenuText[] = { "ALtA", "bAJA", "rSt", "LUZ", "brIL", "CPU", "FIn" };

static const char* messageText;
static bool messageError;
static char textBuffer[16];

static uint16_t buttonEncoder;
static OS_TCB appTCB;
static CPU_STK appStk[TASK_APP_STK_SIZE];
static OS_Q appQ;
static OS_TMR doorTmr;

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
// Tarea y FSM
static void AppTask(void *p_arg);
static void Dispatch(app_event_t ev, uint16_t data);
static void GoTo(state_func_t next);
static void Resume(state_func_t next);
static void SetTimeout(uint32_t ms);
static void Boot(void);
static void Save(void);
static void RefreshErrorLed(void);
static void ShowMessage(const char* text, bool error, state_func_t next, uint32_t ms);

// Callbacks de los drivers
static void OnEncoderTurn(uint8_t turnDir);
static void OnButton(uint16_t buttonId, uint8_t buttonData);
static void OnCardSwipe(void* user_data);
static void OnDoorTimer(void *p_tmr, void *p_arg);

// Ingreso de numeros (como EnteringData del TP1)
static void ClearInputVariables(int digits, bool hidden);
static bool EnteringData(app_event_t ev, uint16_t data);
static void ShowInput(void);

// Acceso
static void ProcessID(const char* pID);
static void CheckPIN(void);
static bool IsLocked(uint8_t user);
static void AccessGranted(void);
static void UpdateMatrixFloor(uint8_t floor);
static void OpenUserMenu(state_func_t calledFrom);
static uint8_t UserMenuItems(void);
static uint8_t MenuMove(uint16_t turnDir, uint8_t index, uint8_t count, bool wrap);
static void ShowLevel(char c0, char c1, uint8_t level);
static void ShowFloor(void);

// Estados del TP1
void State_Idle(app_event_t ev, uint16_t data);
void State_EnteringPin(app_event_t ev, uint16_t data);
void State_Cooldown(app_event_t ev, uint16_t data);
void State_Open(app_event_t ev, uint16_t data);
void State_UserMenu(app_event_t ev, uint16_t data);
void State_BrightnessMenu(app_event_t ev, uint16_t data);

// Estados que agrega el TPF
void State_ChangePin(app_event_t ev, uint16_t data);
void State_AdminMenu(app_event_t ev, uint16_t data);
void State_AddFloor(app_event_t ev, uint16_t data);
void State_AddId(app_event_t ev, uint16_t data);
void State_AddPin(app_event_t ev, uint16_t data);
void State_DeleteFloor(app_event_t ev, uint16_t data);
void State_DeleteUser(app_event_t ev, uint16_t data);
void State_DeleteConfirm(app_event_t ev, uint16_t data);
void State_ResetConfirm(app_event_t ev, uint16_t data);
void State_MatrixBrightness(app_event_t ev, uint16_t data);
void State_Cpu(app_event_t ev, uint16_t data);

/*******************************************************************************
 *                             FUNCIONES GLOBALES
 ******************************************************************************/

/* Funcion de inicializacion */
void App_Init(void)
{
	OS_ERR err;
	OSQCreate(&appQ, "App Q", APP_Q_SIZE, &err);
	OSTmrCreate(&doorTmr, "Door", MS_TO_TMR(CFG_OPEN_MS), 0u, OS_OPT_TMR_ONE_SHOT,
				(OS_TMR_CALLBACK_PTR)OnDoorTimer, NULL, &err);
	OSTaskCreate(&appTCB, "App", AppTask, NULL, TASK_APP_PRIO,
				 appStk, TASK_STK_LIMIT(TASK_APP_STK_SIZE), TASK_APP_STK_SIZE,
				 0u, 0u, NULL, OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &err);
}

void App_PostEvent(app_event_t ev, uint16_t data)
{
	OS_ERR err;
	// Si la cola se llena el evento se descarta (no pasa con 16 lugares)
	OSQPost(&appQ, (void*)(uintptr_t)ev, (OS_MSG_SIZE)data, OS_OPT_POST_FIFO, &err);
}

/*******************************************************************************
 *                              TAREA Y FSM
 ******************************************************************************/

/* Reemplaza al loop infinito del TP1 que llamaba a App_Run() */
static void AppTask(void *p_arg)
{
	OS_ERR err;
	OS_MSG_SIZE size;

	// Arranco los perifericos (en el TP1 estaba en App_Init)
	MagBandInit(PIN_CARD_DATA, PIN_CARD_CLK, PIN_CARD_EN, OnCardSwipe);
	EncoderInit(PIN_ENC_A, PIN_ENC_B, OnEncoderTurn);
	buttonEncoder = NewButton(PIN_ENC_SW, false, OnButton);
	Boot();

	for (;;)
	{
		OS_TICK timeout = 0u;		// 0 = sin plazo, esperar para siempre
		if (stateMachine.cooldownTicks != 0u)
		{
			int32_t left = (int32_t)(stateMachine.cooldownStartTime + stateMachine.cooldownTicks - OSTimeGet(&err));
			timeout = (left > 0) ? (OS_TICK)left : 1u;
		}

		void* msg = OSQPend(&appQ, timeout, OS_OPT_PEND_BLOCKING, &size, NULL, &err);
		if (err == OS_ERR_TIMEOUT)
		{
			stateMachine.cooldownTicks = 0u;
			Dispatch(EV_TIMEOUT, 0u);
		}
		else if (err == OS_ERR_NONE)
		{
			Dispatch((app_event_t)(uintptr_t)msg, (uint16_t)size);
		}
	}
}

// Lo que se atiende igual en cualquier estado; despues el evento pasa al estado actual
static void Dispatch(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_CARD:
		// Se decodifica siempre y se libera el lector, aunque el estado no use la tarjeta
		data = bandaMag_getID(card_string) ? 1u : 0u;
		bandaMag_reset();
		break;

	case EV_DOOR_CLOSE:
		DisplaySetLeds(LED_ACCESS, LED_OFF);
		return;

	default:
		break;
	}
	stateMachine.pStateFunc(ev, data);
}

static void GoTo(state_func_t next)
{
	stateMachine.pStateFunc = next;
	stateMachine.cooldownTicks = 0u;
	// Como en el TP1, la lectora solo se escucha mientras se espera un ID
	MagBandEnableInt((next == State_Idle) || (next == State_AddId));
	next(EV_ENTER, 0u);
}

static void Resume(state_func_t next)
{
	stateMachine.pStateFunc = next;
	stateMachine.cooldownTicks = 0u;
	MagBandEnableInt((next == State_Idle) || (next == State_AddId));
	next(EV_RESUME, 0u);
}

static void SetTimeout(uint32_t ms)
{
	OS_ERR err;
	stateMachine.cooldownStartTime = OSTimeGet(&err);
	stateMachine.cooldownTicks = MS_TO_TICKS(ms);
}

static void Save(void)
{
	StorageSave(SegurityGetData(), sizeof(persist_t));
}

// LED rojo: fijo mientras se muestra un mensaje de error
static void RefreshErrorLed(void)
{
	DisplaySetLeds(LED_ERROR, messageError ? LED_ON : LED_OFF);
}

/* Muestra un texto durante ms (0 = lo que haga falta para leerlo) y despues va a next */
static void ShowMessage(const char* text, bool error, state_func_t next, uint32_t ms)
{
	if (ms == 0u)
	{
		// Los textos con carrusel: 600 ms quieto, el recorrido hasta la ultima letra y 1.5 s mas para leer el final
		uint32_t len = (uint32_t)strlen(text);
		ms = (len <= DISPLAY_DIGITS) ? CFG_MSG_MS : (600u + (len - DISPLAY_DIGITS) * DEFAULT_CARRUSEL_TIME + 1500u);
		ms = (ms < CFG_MSG_MS) ? CFG_MSG_MS : ((ms > 6000u) ? 6000u : ms);
	}
	messageText = text;
	messageError = error;
	stateMachine.pStateAfterCooldownFunc = next;
	GoTo(State_Cooldown);
	SetTimeout(ms);
}

static void Boot(void)
{
	persist_t* pData = SegurityGetData();

	// Mantener apretado el encoder al encender restaura los valores de fabrica
	bool factory = ButtonIsPressed(buttonEncoder);
	if (factory || !StorageLoad(pData, sizeof(*pData)))
	{
		SegurityLoadDefaults();
		Save();
	}
	SeguritySanitize();

	for (uint8_t i = 0; i <= MAX_USERS; i++)
	{
		stateMachine.remainingAttemps[i] = CFG_MAX_PIN_ATTEMPTS;
		stateMachine.lockedUntil[i] = 0u;
	}

	DisplaySetBrightnessLevel(pData->displayBright);
	MatrixViewSetBrightness(pData->matrixBright);
	for (uint8_t floor = 1; floor <= FLOORS; floor++)
	{
		UpdateMatrixFloor(floor);
	}
	RefreshErrorLed();

	stateMachine.pStateFunc = State_Idle;
	if (hw_ClockIsInternal())
	{
		// el cristal no arranco: funciona igual con el reloj interno, pero conviene revisarlo
		ShowMessage("SIn CrIStAL", true, State_Idle, 0u);
	}
	else if (factory)
	{
		ShowMessage("FAbrICA", false, State_Idle, 0u);
	}
	else
	{
		GoTo(State_Idle);		// sin saludo: arranca directo en "Ingrese ID"
	}
}

/*******************************************************************************
 *                          CALLBACKS DE LOS DRIVERS
 ******************************************************************************/

// Contexto de ISR
static void OnEncoderTurn(uint8_t turnDir)
{
	App_PostEvent(EV_ENCODER, turnDir);
}

// Contexto de la tarea Button
static void OnButton(uint16_t buttonId, uint8_t buttonData)
{
	App_PostEvent(EV_BUTTON, buttonData);
}

// Contexto de ISR
static void OnCardSwipe(void* user_data)
{
	App_PostEvent(EV_CARD, 0u);
}

// Contexto de la tarea de timers del OS: no se toca el display desde aca
static void OnDoorTimer(void *p_tmr, void *p_arg)
{
	App_PostEvent(EV_DOOR_CLOSE, 0u);
}

/*******************************************************************************
 *                          INGRESO DE NUMEROS (TP1)
 ******************************************************************************/

/* Limpia lo que se esta ingresando (como en el TP1) */
static void ClearInputVariables(int digits, bool hidden)
{
	memset(input_string, 0, MAX_STRING_LENGTH);
	currentDigit = 0;
	currentNum = NO_NUM;
	maxDigits = digits;
	hiddenInput = hidden;
}

/*
 * Lectura del encoder y del boton para ingresar un numero (EnteringData del TP1).
 * Devuelve true cuando el numero esta listo en input_string:
 *   - con el boton mantenido (BUTTON_HELD), o
 *   - con el click que completa el ultimo digito posible.
 */
static bool EnteringData(app_event_t ev, uint16_t data)
{
	if (ev == EV_ENCODER)
	{
		if (data == RIGHT)
		{
			if (currentNum == NO_NUM)
			{
				currentNum = '0';		// el primer giro muestra el 0 (como en el TP1)
			}
			else if (currentNum != '9')
			{
				currentNum++;
			}
		}
		else if ((currentNum == NO_NUM) || (currentNum == '0'))
		{
			// izquierda estando en 0: vuelvo al digito anterior para corregirlo
			if (currentDigit > 0)
			{
				currentDigit--;
				currentNum = input_string[currentDigit];
				input_string[currentDigit] = '\0';
			}
			else
			{
				currentNum = '0';
			}
		}
		else
		{
			currentNum--;
		}
		ShowInput();
	}
	else if (ev == EV_BUTTON)
	{
		if (data == BUTTON_PRESSED)
		{
			if (currentNum != NO_NUM)
			{
				input_string[currentDigit++] = currentNum;
				currentNum = NO_NUM;
				if (currentDigit >= maxDigits)
				{
					return true;
				}
			}
			ShowInput();
		}
		else if (data == BUTTON_HELD)
		{
			// Si mantengo el boton, el numero esta listo (cuenta el digito que se ve)
			if (currentNum != NO_NUM)
			{
				input_string[currentDigit++] = currentNum;
				currentNum = NO_NUM;
			}
			return currentDigit > 0;
		}
	}
	return false;
}

/*
 * Muestra los ultimos 4 lugares: los digitos aceptados (o '-' si es un PIN) y a la
 * derecha el que se esta eligiendo, titilando ('_' si todavia no se giro).
 * El punto del primer digito avisa que hay digitos anteriores que no entran.
 */
static void ShowInput(void)
{
	char text[DISPLAY_DIGITS + 2];
	int total = currentDigit + 1;
	int start = (total > (int)DISPLAY_DIGITS) ? (total - (int)DISPLAY_DIGITS) : 0;
	int k = 0;

	for (int p = start; p < total; p++)
	{
		if (p < currentDigit)
		{
			text[k++] = hiddenInput ? '-' : input_string[p];
		}
		else
		{
			text[k++] = (currentNum == NO_NUM) ? '_' : currentNum;
		}
		if ((p == start) && (start > 0))
		{
			text[k++] = '.';
		}
	}
	text[k] = '\0';
	WriteDisplay(text);
	DisplaySetBlink((uint8_t)(1u << (total - start - 1)));
}

/*******************************************************************************
 *                              FUNCIONES DE ACCESO
 ******************************************************************************/

static void ProcessID(const char* pID)
{
	uint8_t user = UserNumber(pID);
	if (user == NO_USER)
	{
		MatrixViewFeedback(MV_FB_DENIED);
		ShowMessage("invalid id", true, State_Idle, 0u);
	}
	else if (IsLocked(user))
	{
		MatrixViewFeedback(MV_FB_LOCKED);
		ShowMessage("bLoQUEAdo", true, State_Idle, 0u);
	}
	else
	{
		stateMachine.validID = true;
		stateMachine.user = user;
		strcpy(id_string, pID);
		DisplaySetLeds(LED_ID, LED_ON);
		MatrixViewFeedback(MV_FB_ID_OK);
		GoTo(State_EnteringPin);
	}
}

static void CheckPIN(void)
{
	uint8_t user = stateMachine.user;

	if (Alohomora(id_string, input_string))
	{
		stateMachine.validPIN = true;
		stateMachine.remainingAttemps[user] = CFG_MAX_PIN_ATTEMPTS;
		if (SegurityGetPermissions(user) == MASTER)
		{
			stateMachine.menuState = ADM_ADD;
			GoTo(State_AdminMenu);
		}
		else
		{
			AccessGranted();
		}
	}
	else if (--stateMachine.remainingAttemps[user] == 0u)
	{
		// Se agotaron los intentos: el ID queda bloqueado
		OS_ERR err;
		stateMachine.lockedUntil[user] = OSTimeGet(&err) + MS_TO_TICKS(CFG_LOCK_MS);
		if (stateMachine.lockedUntil[user] == 0u)
		{
			stateMachine.lockedUntil[user] = 1u;	// 0 significa "sin bloqueo"
		}
		stateMachine.remainingAttemps[user] = CFG_MAX_PIN_ATTEMPTS;
		DisplaySetLeds(LED_ID, LED_OFF);
		MatrixViewFeedback(MV_FB_LOCKED);
		ShowMessage("bLoQUEAdo", true, State_Idle, 0u);
	}
	else
	{
		// Como en el TP1: "invalid pin", LED rojo y 3 s de espera antes de reintentar
		MatrixViewFeedback(MV_FB_DENIED);
		ShowMessage("invalid pin", true, State_EnteringPin, CFG_INVALID_PIN_MS);
	}
}

static bool IsLocked(uint8_t user)
{
	OS_ERR err;
	if (stateMachine.lockedUntil[user] == 0u)
	{
		return false;
	}
	if ((int32_t)(stateMachine.lockedUntil[user] - OSTimeGet(&err)) > 0)
	{
		return true;
	}
	stateMachine.lockedUntil[user] = 0u;
	return false;
}

static void UpdateMatrixFloor(uint8_t floor)
{
	MatrixViewSetOccupancy((uint8_t)(floor - 1u), SegurityOccupancy(floor));
}

// Ingreso valido: cambia la ocupacion, actualiza la matriz y abre el pestillo
static void AccessGranted(void)
{
	OS_ERR err;
	uint8_t user = stateMachine.user;
	bool inside = SegurityToggleInside(user);

	// Primero la matriz: el comando se encola sin esperar y la tarea Matrix lo dibuja enseguida
	UpdateMatrixFloor(SegurityGetFloor(user));
	MatrixViewFeedback(inside ? MV_FB_ENTER : MV_FB_EXIT);
	Save();

	DisplaySetLeds(LED_ID, LED_OFF);
	DisplaySetLeds(LED_ACCESS, LED_ON);
	OSTmrStart(&doorTmr, &err);
	GoTo(State_Open);
}

static void OpenUserMenu(state_func_t calledFrom)
{
	stateMachine.pMenuCalledFrom = calledFrom;
	stateMachine.menuState = CANCEL;
	GoTo(State_UserMenu);
}

// Con el pestillo abierto (PIN ya validado) se puede cambiar el PIN
static uint8_t UserMenuItems(void)
{
	return (stateMachine.pMenuCalledFrom == State_Open) ? 4u : 3u;
}

static uint8_t MenuMove(uint16_t turnDir, uint8_t index, uint8_t count, bool wrap)
{
	if (turnDir == RIGHT)
	{
		return (index + 1u < count) ? (uint8_t)(index + 1u) : (wrap ? 0u : index);
	}
	return (index > 0u) ? (uint8_t)(index - 1u) : (wrap ? (uint8_t)(count - 1u) : index);
}

// "br 5": dos letras y el nivel titilando
static void ShowLevel(char c0, char c1, uint8_t level)
{
	char text[5] = { c0, c1, ' ', (char)('0' + level), '\0' };
	WriteDisplay(text);
	DisplaySetBlink(0x08u);
}

// "P1 3": piso 1 con 3 usuarios registrados
static void ShowFloor(void)
{
	char text[5] = { 'P', (char)('0' + stateMachine.selectedFloor), ' ',
					 (char)('0' + SegurityRegistered(stateMachine.selectedFloor)), '\0' };
	WriteDisplay(text);
	DisplaySetBlink(0x02u);
}

/*******************************************************************************
 *                              ESTADOS DEL TP1
 ******************************************************************************/

void State_Idle(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
		ClearInputVariables(ID_MAX_LENGTH, false);
		stateMachine.validID = false;
		stateMachine.validPIN = false;
		stateMachine.user = NO_USER;
		DisplaySetLeds(LED_ID, LED_OFF);
		MatrixViewSetAdmin(false);
		WriteDisplay("Ingrese ID");
		break;

	case EV_RESUME:
		if ((currentDigit == 0) && (currentNum == NO_NUM))
		{
			WriteDisplay("Ingrese ID");
		}
		else
		{
			ShowInput();
			SetTimeout(CFG_INACTIVITY_MS);
		}
		break;

	case EV_TIMEOUT:
		GoTo(State_Idle);		// nadie termino de ingresar el ID
		break;

	case EV_CARD:
		if (data)
		{
			// Si se pasa la tarjeta, evaluo el ID (se muestra como en el TP1)
			WriteDisplay(card_string);
			ProcessID(card_string);
		}
		else
		{
			MatrixViewFeedback(MV_FB_CARD_ERR);
			ShowMessage("error tarjeta", true, State_Idle, 0u);
		}
		break;

	case EV_BUTTON:
		if (data == BUTTON_LONG_HELD)
		{
			OpenUserMenu(State_Idle);
			break;
		}
		/* fall through */
	case EV_ENCODER:
		SetTimeout(CFG_INACTIVITY_MS);
		if (EnteringData(ev, data))
		{
			ProcessID(input_string);
		}
		else if ((ev == EV_BUTTON) && (data == BUTTON_HELD))
		{
			ShowInput();		// mantener sin digitos: muestra el editor
		}
		break;

	default:
		break;
	}
}

void State_EnteringPin(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
		ClearInputVariables(PIN_MAX_LENGTH, true);
		if (stateMachine.remainingAttemps[stateMachine.user] == CFG_MAX_PIN_ATTEMPTS)
		{
			WriteDisplay("valid id");
		}
		else
		{
			// despues de un PIN incorrecto: cuantos intentos quedan
			strcpy(textBuffer, "rEStAn 0");
			textBuffer[7] = (char)('0' + stateMachine.remainingAttemps[stateMachine.user]);
			WriteDisplay(textBuffer);
		}
		SetTimeout(CFG_INACTIVITY_MS);
		break;

	case EV_RESUME:
		if ((currentDigit == 0) && (currentNum == NO_NUM))
		{
			WriteDisplay("PIn");
		}
		else
		{
			ShowInput();
		}
		SetTimeout(CFG_INACTIVITY_MS);
		break;

	case EV_TIMEOUT:
		GoTo(State_Idle);
		break;

	case EV_BUTTON:
		if (data == BUTTON_LONG_HELD)
		{
			OpenUserMenu(State_EnteringPin);
			break;
		}
		/* fall through */
	case EV_ENCODER:
		SetTimeout(CFG_INACTIVITY_MS);
		if (EnteringData(ev, data))
		{
			CheckPIN();
		}
		break;

	default:
		break;
	}
}

/* Muestra un mensaje y espera (el cooldown del TP1). Mientras tanto no se aceptan entradas. */
void State_Cooldown(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
		WriteDisplay(messageText);
		RefreshErrorLed();
		break;

	case EV_TIMEOUT:
		messageError = false;
		RefreshErrorLed();
		GoTo((stateMachine.pStateAfterCooldownFunc != NULL) ? stateMachine.pStateAfterCooldownFunc : State_Idle);
		break;

	default:
		break;
	}
}

/* Pestillo abierto 5 s (el cooldown de "open" del TP1). Mantener > 3 s abre el menu con "PIn". */
void State_Open(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	{
		bool inside = SegurityIsInside(stateMachine.user);
		strcpy(textBuffer, inside ? "open P0 In" : "open P0 out");
		textBuffer[6] = (char)('0' + SegurityGetFloor(stateMachine.user));
		WriteDisplay(textBuffer);
		SetTimeout(CFG_OPEN_MS);
		break;
	}

	case EV_RESUME:
	case EV_TIMEOUT:
		GoTo(State_Idle);
		break;

	case EV_BUTTON:
		if (data == BUTTON_LONG_HELD)
		{
			OpenUserMenu(State_Open);
		}
		break;

	default:
		break;
	}
}

void State_UserMenu(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		WriteDisplay(userMenuText[stateMachine.menuState]);
		SetTimeout(CFG_INACTIVITY_MS);
		break;

	case EV_TIMEOUT:
		GoTo(State_Idle);
		break;

	case EV_ENCODER:
		// derecha: siguiente opcion, izquierda: la anterior (sin dar la vuelta, como en el TP1)
		stateMachine.menuState = MenuMove(data, stateMachine.menuState, UserMenuItems(), false);
		WriteDisplay(userMenuText[stateMachine.menuState]);
		SetTimeout(CFG_INACTIVITY_MS);
		break;

	case EV_BUTTON:
		if (data == BUTTON_PRESSED)
		{
			switch (stateMachine.menuState)
			{
			case CANCEL:		// cancelar: vuelve al inicio
				GoTo(State_Idle);
				break;
			case BRIGHTNESS:	// brillo
				GoTo(State_BrightnessMenu);
				break;
			case CHANGE_PIN:
				GoTo(State_ChangePin);
				break;
			default:			// volver
				Resume(stateMachine.pMenuCalledFrom);
				break;
			}
		}
		else
		{
			Resume(stateMachine.pMenuCalledFrom);	// mantener: volver
		}
		break;

	default:
		break;
	}
}

void State_BrightnessMenu(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		stateMachine.brightnessLevel = DisplayGetBrightnessLevel();
		ShowLevel('b', 'r', stateMachine.brightnessLevel);
		SetTimeout(CFG_INACTIVITY_MS);
		break;

	case EV_ENCODER:
		if ((data == RIGHT) && (stateMachine.brightnessLevel < DISPLAY_BRIGHT_MAX))
		{
			stateMachine.brightnessLevel++;
		}
		else if ((data == LEFT) && (stateMachine.brightnessLevel > DISPLAY_BRIGHT_MIN))
		{
			stateMachine.brightnessLevel--;
		}
		DisplaySetBrightnessLevel(stateMachine.brightnessLevel);
		ShowLevel('b', 'r', stateMachine.brightnessLevel);
		SetTimeout(CFG_INACTIVITY_MS);
		break;

	case EV_BUTTON:
	case EV_TIMEOUT:
		// Cualquier pulsacion confirma y vuelve a donde estaba (como en el TP1)
		SegurityGetData()->displayBright = stateMachine.brightnessLevel;
		Save();
		Resume(stateMachine.pMenuCalledFrom);
		break;

	default:
		break;
	}
}

/*******************************************************************************
 *                           ESTADOS QUE AGREGA EL TPF
 ******************************************************************************/

void State_ChangePin(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		ClearInputVariables(PIN_MAX_LENGTH, true);
		WriteDisplay("PIn nUEvo");
		SetTimeout(CFG_INACTIVITY_MS);
		break;

	case EV_TIMEOUT:
		GoTo(State_Idle);
		break;

	case EV_BUTTON:
		if (data == BUTTON_LONG_HELD)
		{
			Resume(State_UserMenu);
			break;
		}
		/* fall through */
	case EV_ENCODER:
		SetTimeout(CFG_INACTIVITY_MS);
		if (EnteringData(ev, data))
		{
			if (SegurityChangePIN(stateMachine.user, input_string))
			{
				Save();
				MatrixViewFeedback(MV_FB_SAVED);
				ShowMessage("PIn oK", false, State_Idle, 0u);
			}
			else
			{
				ShowMessage("PIn 4 o 5", true, State_ChangePin, 0u);	// menos de 4 digitos
			}
		}
		break;

	default:
		break;
	}
}

void State_AdminMenu(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		DisplaySetLeds(LED_ID, LED_BLINK);
		MatrixViewSetAdmin(true);
		WriteDisplay(adminMenuText[stateMachine.menuState]);
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_TIMEOUT:
		GoTo(State_Idle);
		break;

	case EV_ENCODER:
		stateMachine.menuState = MenuMove(data, stateMachine.menuState, MENU_ITEMS(adminMenuText), true);
		WriteDisplay(adminMenuText[stateMachine.menuState]);
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_BUTTON:
		if (data != BUTTON_PRESSED)
		{
			GoTo(State_Idle);		// mantener: salir del modo administrador
			break;
		}
		switch (stateMachine.menuState)
		{
		case ADM_ADD:
			stateMachine.selectedFloor = 1u;
			GoTo(State_AddFloor);
			break;
		case ADM_DELETE:
			stateMachine.selectedFloor = 1u;
			GoTo(State_DeleteFloor);
			break;
		case ADM_RESET:
			GoTo(State_ResetConfirm);
			break;
		case ADM_MATRIX:
			GoTo(State_MatrixBrightness);
			break;
		case ADM_BRIGHTNESS:
			stateMachine.pMenuCalledFrom = State_AdminMenu;
			GoTo(State_BrightnessMenu);
			break;
		case ADM_CPU:
			GoTo(State_Cpu);
			break;
		default:
			GoTo(State_Idle);
			break;
		}
		break;

	default:
		break;
	}
}

void State_AddFloor(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		ShowFloor();
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_ENCODER:
		stateMachine.selectedFloor = (uint8_t)(MenuMove(data, (uint8_t)(stateMachine.selectedFloor - 1u), FLOORS, true) + 1u);
		ShowFloor();
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_BUTTON:
		if (data != BUTTON_PRESSED)
		{
			Resume(State_AdminMenu);
		}
		else if (SegurityRegistered(stateMachine.selectedFloor) >= USERS_PER_FLOOR)
		{
			ShowMessage("PISo LLEno", true, State_AddFloor, 0u);
		}
		else
		{
			GoTo(State_AddId);
		}
		break;

	case EV_TIMEOUT:
		Resume(State_AdminMenu);
		break;

	default:
		break;
	}
}

/* ID del usuario nuevo: con el encoder o pasando la tarjeta */
void State_AddId(app_event_t ev, uint16_t data)
{
	const char* pID = NULL;

	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		ClearInputVariables(ID_MAX_LENGTH, false);
		WriteDisplay("Id o tArJEtA");
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		return;

	case EV_TIMEOUT:
		Resume(State_AdminMenu);
		return;

	case EV_CARD:
		// Pasar la tarjeta es la forma comoda de registrar su numero
		if (!data)
		{
			ShowMessage("error tarjeta", true, State_AddId, 0u);
			return;
		}
		pID = card_string;
		break;

	case EV_BUTTON:
		if (data == BUTTON_LONG_HELD)
		{
			Resume(State_AddFloor);
			return;
		}
		/* fall through */
	case EV_ENCODER:
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		if (!EnteringData(ev, data))
		{
			return;
		}
		pID = input_string;
		break;

	default:
		return;
	}

	if (strlen(pID) != ID_MAX_LENGTH)
	{
		ShowMessage("Id 8 dIGItoS", true, State_AddId, 0u);
	}
	else if (IDSentinel(pID))
	{
		ShowMessage("Id rEPEtIdo", true, State_AddId, 0u);
	}
	else
	{
		strcpy(new_id_string, pID);
		GoTo(State_AddPin);
	}
}

void State_AddPin(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		ClearInputVariables(PIN_MAX_LENGTH, true);
		WriteDisplay(new_id_string);		// el ID que se esta dando de alta
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_TIMEOUT:
		Resume(State_AdminMenu);
		break;

	case EV_BUTTON:
		if (data == BUTTON_LONG_HELD)
		{
			GoTo(State_AddId);
			break;
		}
		/* fall through */
	case EV_ENCODER:
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		if (EnteringData(ev, data))
		{
			if (SegurityAddUser(stateMachine.selectedFloor, new_id_string, input_string) != NO_USER)
			{
				Save();
				MatrixViewFeedback(MV_FB_SAVED);
				ShowMessage("ALtA oK", false, State_AdminMenu, 0u);
			}
			else
			{
				ShowMessage("PIn 4 o 5", true, State_AddPin, 0u);
			}
		}
		break;

	default:
		break;
	}
}

void State_DeleteFloor(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		ShowFloor();
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_ENCODER:
		stateMachine.selectedFloor = (uint8_t)(MenuMove(data, (uint8_t)(stateMachine.selectedFloor - 1u), FLOORS, true) + 1u);
		ShowFloor();
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_BUTTON:
		if (data != BUTTON_PRESSED)
		{
			Resume(State_AdminMenu);
		}
		else if (SegurityRegistered(stateMachine.selectedFloor) == 0u)
		{
			ShowMessage("PISo vAcIo", true, State_DeleteFloor, 0u);
		}
		else
		{
			stateMachine.selectedUser = 0u;
			GoTo(State_DeleteUser);
		}
		break;

	case EV_TIMEOUT:
		Resume(State_AdminMenu);
		break;

	default:
		break;
	}
}

/* Recorre los usuarios del piso mostrando su ID */
void State_DeleteUser(app_event_t ev, uint16_t data)
{
	uint8_t count = SegurityRegistered(stateMachine.selectedFloor);

	switch (ev)
	{
	case EV_ENCODER:
		stateMachine.selectedUser = MenuMove(data, stateMachine.selectedUser, count, true);
		/* fall through */
	case EV_ENTER:
	case EV_RESUME:
		memcpy(textBuffer, SegurityGetID(SegurityNthOnFloor(stateMachine.selectedFloor, stateMachine.selectedUser)), ID_MAX_LENGTH);
		textBuffer[ID_MAX_LENGTH] = '\0';
		WriteDisplay(textBuffer);
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_BUTTON:
		if (data == BUTTON_PRESSED)
		{
			GoTo(State_DeleteConfirm);
		}
		else
		{
			Resume(State_DeleteFloor);
		}
		break;

	case EV_TIMEOUT:
		Resume(State_AdminMenu);
		break;

	default:
		break;
	}
}

void State_DeleteConfirm(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		WriteDisplay("bor?");
		DisplaySetBlink(0x08u);
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_BUTTON:
		if (data == BUTTON_PRESSED)
		{
			uint8_t user = SegurityNthOnFloor(stateMachine.selectedFloor, stateMachine.selectedUser);
			bool wasInside = SegurityIsInside(user);
			SegurityDeleteUser(user);
			if (wasInside)
			{
				UpdateMatrixFloor(stateMachine.selectedFloor);
			}
			Save();
			MatrixViewFeedback(MV_FB_SAVED);
			ShowMessage("bAJA oK", false, State_AdminMenu, 0u);
		}
		else
		{
			Resume(State_DeleteUser);
		}
		break;

	case EV_ENCODER:
		Resume(State_DeleteUser);		// girar = no
		break;

	case EV_TIMEOUT:
		Resume(State_AdminMenu);
		break;

	default:
		break;
	}
}

void State_ResetConfirm(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		WriteDisplay("rSt?");
		DisplaySetBlink(0x08u);
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_BUTTON:
		if (data == BUTTON_PRESSED)
		{
			SegurityResetOccupancy();
			for (uint8_t floor = 1; floor <= FLOORS; floor++)
			{
				UpdateMatrixFloor(floor);
			}
			Save();
			MatrixViewFeedback(MV_FB_SAVED);
			ShowMessage("rSt oK", false, State_AdminMenu, 0u);
		}
		else
		{
			Resume(State_AdminMenu);
		}
		break;

	case EV_ENCODER:
	case EV_TIMEOUT:
		Resume(State_AdminMenu);
		break;

	default:
		break;
	}
}

void State_MatrixBrightness(app_event_t ev, uint16_t data)
{
	persist_t* pData = SegurityGetData();

	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
		ShowLevel('L', 'u', pData->matrixBright);
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_ENCODER:
		if ((data == RIGHT) && (pData->matrixBright < MV_BRIGHT_MAX))
		{
			pData->matrixBright++;
		}
		else if ((data == LEFT) && (pData->matrixBright > MV_BRIGHT_MIN))
		{
			pData->matrixBright--;
		}
		MatrixViewSetBrightness(pData->matrixBright);		// vista previa en vivo
		ShowLevel('L', 'u', pData->matrixBright);
		SetTimeout(CFG_ADMIN_INACTIVITY_MS);
		break;

	case EV_BUTTON:
	case EV_TIMEOUT:
		Save();
		Resume(State_AdminMenu);
		break;

	default:
		break;
	}
}

/* Uso de CPU medido por la tarea de estadisticas del OS (en centesimos de %) */
void State_Cpu(app_event_t ev, uint16_t data)
{
	switch (ev)
	{
	case EV_ENTER:
	case EV_RESUME:
	case EV_TIMEOUT:
	{
		uint32_t usage = OSStatTaskCPUUsage;
		if (usage > 9999u)
		{
			usage = 9999u;
		}
		uint32_t whole = usage / 100u;
		uint32_t tenth = (usage % 100u) / 10u;
		textBuffer[0] = 'C';
		textBuffer[1] = (whole >= 10u) ? (char)('0' + whole / 10u) : ' ';
		textBuffer[2] = (char)('0' + whole % 10u);
		textBuffer[3] = '.';
		textBuffer[4] = (char)('0' + tenth);
		textBuffer[5] = '\0';
		WriteDisplay(textBuffer);
		SetTimeout(CFG_CPU_REFRESH_MS);
		break;
	}

	case EV_BUTTON:
		Resume(State_AdminMenu);
		break;

	default:
		break;
	}
}

/*******************************************************************************
 ******************************************************************************/
