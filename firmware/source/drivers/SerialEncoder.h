/*****************************************************************************
  @file     SerialEncoder.h
  @brief    Refresco continuo de dos 74HC595 en cascada con SPI1 + PIT1 + DMA
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _SERIALENCODER_H_
#define _SERIALENCODER_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include "board.h"

/*
 * Funcionamiento: hay SR_SLOTS palabras de 16 bits en RAM. Cada vez que vence
 * el PIT1, el canal 1 del DMA copia la siguiente palabra (ya armada como
 * comando PUSHR) a la FIFO de transmision del SPI1 (una sola posicion: alcanza, el DMA escribe una palabra por milisegundo). El SPI la shiftea a los
 * dos 595 y al terminar el frame sube PCS0, que es el latch (RCLK) de ambos.
 * La CPU no interviene en el multiplexado: solo escribe las palabras.
 *
 * Mapa de bits de cada palabra (MSB se transmite primero). Depende de como esta
 * cableada la placa (board.h):
 *   SR_SEG(s)   -> 595 de segmentos, salidas QA..QH (ver BOARD_SEG_WIRING)
 *   SR_DIGIT(d) -> 74HC139 2A/2B: seleccion de digito
 *   SR_LED(l)   -> 74HC139 1A/1B: seleccion de LED (0 = ninguno)
 * Es el mismo formato que el TP1 (A..DP, Dig0/Dig1, Led0/Led1), pero el TP1 lo
 * mandaba bit a bit desde una ISR y aca lo hace el hardware.
 */

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define SR_SLOTS        4u

#define SR_SEG(s)       ((uint16_t)((uint16_t)(s) << BOARD_SR_SEG_SHIFT))
#define SR_CODE2(c, bitA, bitB) ((uint16_t)((((c) & 1u) << (bitA)) | ((((c) >> 1) & 1u) << (bitB))))
#define SR_DIGIT(d)     SR_CODE2(BOARD_DIGIT_CODE(d), BOARD_SR_DIG_A, BOARD_SR_DIG_B)
#define SR_LED(l)       SR_CODE2(BOARD_LED_CODE(l), BOARD_SR_LED_A, BOARD_SR_LED_B)

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
/**
 * @brief Inicializa el SPI1, el PIT1 y el canal de DMA. Arranca el refresco.
 * @param slotPeriodUs tiempo que permanece cada palabra en la salida
 */
void InitSerialEncoder(uint32_t slotPeriodUs);

/**
 * @brief Actualiza la palabra de un slot. La escritura es atomica (32 bits).
 */
void WriteSerialSlot(uint8_t slot, uint16_t word);

#endif // _SERIALENCODER_H_
