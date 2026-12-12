/*****************************************************************************
  @file     AsciiToSeg7.h
  @brief    Codificacion de ASCII a 7 segmentos
  @author   jtori & jpla
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _ASCIITOSEG7_H_
#define _ASCIITOSEG7_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define CARACTER_OFFSET 10		// las letras empiezan despues de los 10 digitos

// Bit de cada segmento dentro de seg7_t.bits (a = bit 0 ... g = bit 6, punto = bit 7)
#define SEG_A   0x01u
#define SEG_B   0x02u
#define SEG_C   0x04u
#define SEG_D   0x08u
#define SEG_E   0x10u
#define SEG_F   0x20u
#define SEG_G   0x40u
#define SEG_DP  0x80u

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
// Igual que en el TP1 (A..DP), y ademas se puede leer o escribir como un byte
typedef union
{
	struct
	{
		uint8_t A  : 1;
		uint8_t B  : 1;
		uint8_t C  : 1;
		uint8_t D  : 1;
		uint8_t E  : 1;
		uint8_t F  : 1;
		uint8_t G  : 1;
		uint8_t DP : 1;
	};
	uint8_t bits;
} seg7_t;

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
seg7_t binary_to_seg7(uint8_t binary_data);	// 0..15 -> 0..9, A..F
/*
 * Distingue mayusculas y minusculas cuando el display lo permite ('b' / 'B', 'n' / 'N').
 * ' ', '~' y el terminador no prenden nada. Un caracter desconocido se muestra como '-'.
 */
seg7_t ascii_to_seg7(char caracter);

/*
 * Traduce los segmentos a las salidas del 595 segun el cableado de ese digito en la
 * placa: wiring[segmento] = salida (0 = QA ... 7 = QH). Ver BOARD_SEG_WIRING en board.h.
 */
uint8_t seg7_to_board(seg7_t segments, const uint8_t wiring[8]);

#endif // _ASCIITOSEG7_H_
