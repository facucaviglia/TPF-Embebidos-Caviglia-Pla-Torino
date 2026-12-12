/*****************************************************************************
  @file     Button.h
  @brief    Driver de pulsadores con antirrebote y deteccion de pulsacion larga
  @author   jtori
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _BUTTON_H_
#define _BUTTON_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>
#include "gpio.h"

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
// Lo que se reporta de cada pulsacion (mismos valores que en el TP1)
#define BUTTON_IDLE 0
#define BUTTON_PRESSED 1		// click: se solto antes de BUTTON_HOLD_MS
#define BUTTON_HELD 2			// se solto entre BUTTON_HOLD_MS y BUTTON_LONG_HOLD_MS
#define BUTTON_LONG_HELD 3		// se mantuvo BUTTON_LONG_HOLD_MS (se avisa sin esperar a soltar)

#define BUTTON_DEBOUNCE_MS 20u
#define BUTTON_HOLD_MS 1000u
#define BUTTON_LONG_HOLD_MS 3000u
#define BUTTON_MAX_COUNT 2u

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
/*
 * En el TP1 la App leia el estado con readButtonStatus / readButtonData. Con el
 * RTOS no hay polling: la ISR del pin solo despierta a la tarea "Button", que hace
 * el antirrebote y mide el tiempo con delays del OS, y al terminar la pulsacion
 * llama a este callback (desde la tarea, no desde una ISR).
 */
typedef void (*button_callback_t)(uint16_t buttonId, uint8_t buttonData);

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
/**
 * @brief Registra un pulsador. La primera llamada crea la tarea Button.
 *        Llamar despues de OSInit().
 * @param activeHigh true si el pulsador pone el pin en alto (pull-down interno)
 * @return id del pulsador (se le pasa al callback)
 */
uint16_t NewButton(pin_t pin, bool activeHigh, button_callback_t buttonCallback);

// Nivel actual del pulsador, sin antirrebote (true = apretado)
bool ButtonIsPressed(uint16_t buttonId);

#endif // _BUTTON_H_
