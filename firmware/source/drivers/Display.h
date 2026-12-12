/*****************************************************************************
  @file     Display.h
  @brief    Driver del display (4 digitos de 7 segmentos + 3 LEDs)
  @author   jtori & jpla
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef DRIVERS_DISPLAY_H_
#define DRIVERS_DISPLAY_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>

/*
 * Misma interfaz que el driver del TP1. Lo que cambia es como llega al hardware:
 * en el TP1 una ISR periodica mandaba cada digito bit a bit a los 595; aca el
 * multiplexado lo hacen SPI1 + PIT + DMA sin intervencion de la CPU
 * (SerialEncoder.c) y este modulo solo arma las 4 palabras.
 *
 * El carrusel (scroll de los textos largos) y el parpadeo los avanza un timer del
 * OS. El estado lo comparten la tarea que escribe y la tarea de timers, por eso
 * esta protegido con un mutex. Todas las funciones se llaman desde tareas.
 */

/*******************************************************************************
 *                                 DEFINICIONES
 ******************************************************************************/
#define DISPLAY_DIGITS 4u
#define DISPLAY_MAX_TEXT 40u
#define DISPLAY_BRIGHT_MIN 1u
#define DISPLAY_BRIGHT_MAX 8u
#define DEFAULT_BRIGHTNESS_LEVEL 5u
#define DEFAULT_CARRUSEL_TIME 300u		// ms por letra

// LEDs de la placa (igual que en el TP1: verde = acceso, rojo = error, el tercero = ID validado)
#define LED_ACCESS 1	// D3 verde: pestillo abierto
#define LED_ERROR 2		// D4 rojo: error / matriz desconectada
#define LED_ID 3		// D5: ID validado (fijo) / modo administrador (titila)

// Modos de DisplaySetLeds (false / true siguen sirviendo como en el TP1)
#define LED_OFF 0
#define LED_ON 1
#define LED_BLINK 2

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
void DisplayInit(void);								// arranca el driver (despues de OSInit)
void WriteDisplay(const char* pData);				// escribe un texto: si no entra, carrusel
void ClearDisplay(void);							// todos los segmentos y LEDs apagados
void DisplaySetLeds(uint8_t ledNum, uint8_t ledMode);	// LEDs de la placa: LED_OFF / LED_ON / LED_BLINK
void DisplaySetCarruselTime(uint16_t miliSecs);		// tiempo por letra del carrusel

/*
 * Parpadeo de digitos (lo usa el editor de numeros para marcar el digito actual).
 * bit i = el digito i parpadea (digito 0 = el de la izquierda). WriteDisplay lo borra.
 */
void DisplaySetBlink(uint8_t blinkMask);

/*
 * @param level de DISPLAY_BRIGHT_MIN a DISPLAY_BRIGHT_MAX (mas alto = mas brillo)
 * @return true si el cambio se hizo
 */
bool DisplaySetBrightnessLevel(uint8_t level);
uint8_t DisplayGetBrightnessLevel(void);

#endif /* DRIVERS_DISPLAY_H_ */
