/*****************************************************************************
  @file     StateMachine.h
  @brief    Estructura de la maquina de estados de la App
  @author   Group 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _STATEMACHINE_H_
#define _STATEMACHINE_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>
#include <os.h>
#include "App.h"
#include "Segurity.h"

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
/*
 * Igual que en el TP1 cada estado es una funcion y pStateFunc apunta al actual.
 * La diferencia es que ahora la funcion recibe el evento que la desperto en lugar
 * de leer los drivers en cada vuelta del loop.
 */
typedef void (*state_func_t)(app_event_t ev, uint16_t data);

typedef struct {
	state_func_t pStateFunc;				// estado actual
	state_func_t pStateAfterCooldownFunc;	// a donde ir cuando termina un mensaje (State_Cooldown)
	state_func_t pMenuCalledFrom;			// a donde vuelve el menu de usuario ("Volver")

	// Plazo del estado actual: lo resuelve el timeout del OSQPend (0 = sin plazo)
	OS_TICK cooldownStartTime;
	OS_TICK cooldownTicks;

	bool validID;
	bool validPIN;
	uint8_t user;							// numero de usuario (UserNumber), NO_USER si no hay

	// Intentos de PIN por usuario: al agotarlos el ID queda bloqueado CFG_LOCK_MS
	uint8_t remainingAttemps[MAX_USERS + 1];
	OS_TICK lockedUntil[MAX_USERS + 1];		// 0 = no esta bloqueado

	uint8_t menuState;						// opcion elegida del menu actual
	uint8_t brightnessLevel;
	uint8_t selectedFloor;					// administracion: piso elegido (1..3)
	uint8_t selectedUser;					// administracion: n-esimo usuario del piso
} StateMachine;

#endif // _STATEMACHINE_H_
