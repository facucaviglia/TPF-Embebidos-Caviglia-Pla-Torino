/*****************************************************************************
  @file     App.h
  @brief    Thread principal: control de acceso del TP1 sobre uC/OS-III
  @author   Group 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _APP_H_
#define _APP_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>

/*******************************************************************************
 *                                ENUMERACIONES
 ******************************************************************************/
/*
 * Eventos que recibe la App por su cola. Son lo mismo que en el TP1 leia App_Run()
 * en cada vuelta (readEncoderData, readButtonData, MagBandGetStatus), pero ahora
 * los drivers los mandan cuando pasan y la tarea queda bloqueada mientras tanto.
 */
enum AppEvents
{
	EV_NONE,
	EV_ENTER,		// al entrar a un estado (lo genera la FSM, no viene de la cola)
	EV_RESUME,		// al volver a un estado sin reiniciarlo (ej: "Volver" del menu)
	EV_TIMEOUT,		// vencio el plazo del estado actual
	EV_ENCODER,		// data = LEFT / RIGHT (encoder.h)
	EV_BUTTON,		// data = BUTTON_PRESSED / BUTTON_HELD / BUTTON_LONG_HELD (Button.h)
	EV_CARD,		// termino una pasada de tarjeta (data = 1 si se leyo bien)
	EV_DOOR_CLOSE	// vencio el tiempo del pestillo
};

typedef uint8_t app_event_t;

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
/**
 * @brief Crea la cola de eventos, el timer del pestillo y la tarea App.
 *        Llamar despues de DisplayInit(), StorageInit() y MatrixViewInit().
 */
void App_Init(void);

/**
 * @brief Encola un evento para la App. Se puede llamar desde tareas, callbacks de
 *        timers del OS e ISRs. El evento viaja en el puntero del mensaje y el dato
 *        en el tamano: no hace falta reservar memoria.
 */
void App_PostEvent(app_event_t ev, uint16_t data);

#endif // _APP_H_
