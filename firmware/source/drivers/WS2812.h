/*****************************************************************************
  @file     WS2812.h
  @brief    Driver de LEDs WS2812B con FTM0 (PWM) + DMA
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _WS2812_H_
#define _WS2812_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>

/*
 * Cada bit del protocolo es un periodo de PWM de 1.26 us (FTM0, MOD = 62).
 * Un '0' es un pulso alto de 0.4 us y un '1' uno de 0.8 us. El DMA escribe el
 * duty del bit siguiente en el CnV del canal de salida en cada periodo; el
 * pedido de DMA lo genera otro canal del FTM (sin pin) al principio del
 * periodo. Como en modo PWM el CnV queda en buffer hasta el fin del periodo,
 * hay casi un periodo entero de margen para la escritura.
 *
 * Al final del frame se agregan periodos con duty 0 que forman el reset
 * (> 280 us). El fin del DMA genera una interrupcion que postea un semaforo:
 * WS2812Show() bloquea a la tarea que la llama (no hace polling).
 */

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define WS2812_MAX_LEDS     64u

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
typedef struct {
	uint8_t r;
	uint8_t g;
	uint8_t b;
} rgb_t;

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
void WS2812Init(void);

/**
 * @brief Envia los colores y espera a que termine la transmision (incluido el reset).
 *        Llamar desde una tarea.
 * @return false si el DMA no termino a tiempo
 */
bool WS2812Show(const rgb_t *pixels, uint16_t count);

#endif // _WS2812_H_
