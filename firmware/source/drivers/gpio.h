/*****************************************************************************
  @file     gpio.h
  @brief    Servicios simples de GPIO (estilo Arduino) con interrupciones por pin
  @author   Grupo 2 (basado en el driver de Nicolas Magliola y el del TP1)
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _GPIO_H_
#define _GPIO_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "Callback.h"

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

// Ports
enum { PA, PB, PC, PD, PE };

// Convert port and number into pin ID
// Ex: PTB5  -> PORTNUM2PIN(PB,5)  -> 0x25
//     PTC22 -> PORTNUM2PIN(PC,22) -> 0x56
#define PORTNUM2PIN(p,n)    (((p)<<5) + (n))
#define PIN2PORT(p)         (((p)>>5) & 0x07)
#define PIN2NUM(p)          ((p) & 0x1F)

// Modes
#ifndef INPUT
#define INPUT               0
#define OUTPUT              1
#define INPUT_PULLUP        2
#define INPUT_PULLDOWN      3
#endif // INPUT

// Digital values
#ifndef LOW
#define LOW     0
#define HIGH    1
#endif // LOW

// IRQC modes (valor del campo IRQC del PCR, igual que en el gpio.h del TP1)
#ifndef IRQCMODES
#define IRQCMODES
#define NO_INT				0b0000
#define FLAG_INT_POSEDGE	0b1001
#define FLAG_INT_NEGEDGE	0b1010
#define FLAG_INT_EDGE		0b1011
#endif

/*******************************************************************************
 *                                   OBJETOS
 ******************************************************************************/

typedef uint8_t pin_t;

// Los callbacks de interrupcion (Callback.h) corren en contexto de ISR, ya dentro de OSIntEnter()

/*******************************************************************************
 *                                  PROTOTIPOS
 ******************************************************************************/

/**
 * @brief Configura el pin como GPIO de entrada o salida
 * @param pin pin segun PORTNUM2PIN
 * @param mode INPUT, OUTPUT, INPUT_PULLUP o INPUT_PULLDOWN
 */
void gpioMode(pin_t pin, uint8_t mode);

/**
 * @brief Conecta el pin a un periferico (ALTx) en lugar del GPIO
 * @param pin pin segun PORTNUM2PIN
 * @param alt numero de mux (2..7)
 * @param highDrive true para habilitar Drive Strength alto
 */
void gpioSetMux(pin_t pin, uint8_t alt, bool highDrive);

/**
 * @brief Configura la interrupcion del pin. Habilita la IRQ del puerto en el NVIC.
 * @param pin pin segun PORTNUM2PIN
 * @param interrupt_mode NO_INT, FLAG_INT_POSEDGE, FLAG_INT_NEGEDGE o FLAG_INT_EDGE
 * @param pCallback funcion a llamar desde la ISR (puede ser NULL al deshabilitar)
 * @param user_data puntero que se le pasa a la funcion
 */
void gpioSetupISR(pin_t pin, uint8_t interrupt_mode, callback *pCallback, void *user_data);

/**
 * @brief Habilita el filtro digital del puerto (reloj LPO de 1 kHz) para el pin
 * @param pin pin segun PORTNUM2PIN
 * @param widthMs ancho minimo del pulso en ms (0..31). Es comun a todo el puerto.
 */
void gpioDigitalFilter(pin_t pin, uint8_t widthMs);

void gpioWrite(pin_t pin, bool value);
void gpioToggle(pin_t pin);
bool gpioRead(pin_t pin);

// Escrituras rapidas para test points (un solo store, sin read-modify-write)
void gpioSetFast(pin_t pin);
void gpioClearFast(pin_t pin);

/*******************************************************************************
 ******************************************************************************/

#endif // _GPIO_H_
