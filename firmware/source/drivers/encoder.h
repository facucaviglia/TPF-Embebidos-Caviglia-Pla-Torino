/*****************************************************************************
  @file     encoder.h
  @brief    Header del driver del encoder
  @author   jtori & jpla
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _ENCODER_H_
#define _ENCODER_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdbool.h>
#include <stdint.h>
#include "board.h"

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define LEFT 0		// giro antihorario
#define RIGHT 1		// giro horario

// Si en la placa el sentido de giro queda invertido, cambiar a 1
#define ENC_INVERT 0

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
/*
 * En el TP1 la aplicacion preguntaba (readEncoderStatus / readEncoderData).
 * Con el RTOS no se hace polling: la ISR llama a este callback con LEFT o RIGHT
 * cada vez que el encoder llega a un detent, y el callback lo encola para la App.
 */
typedef void (*encoder_callback_t)(uint8_t turnDir);	// corre en contexto de ISR

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
// para inicializar el encoder (A y B con pull-up interno, interrupcion en ambos flancos)
bool EncoderInit(pin_t senA, pin_t senB, encoder_callback_t turnCallback);

#endif // _ENCODER_H_
