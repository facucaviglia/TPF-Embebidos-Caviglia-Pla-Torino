/*****************************************************************************
  @file     board.h
  @brief    Pinout de la placa del TPF (modulo breakout K64F de la catedra)
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _BOARD_H_
#define _BOARD_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/

#include "gpio.h"

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

/*
 * El breakout de la catedra conecta el pin N del header con el pin N del
 * MK64FN1M0VLL12 (LQFP-100). Entre parentesis va el numero de pin del micro,
 * que es tambien el pin del header del breakout (CN1: 1-25, CN3: 26-50,
 * CN4: 51-75, CN2: 76-100).
 *
 * Reservados (no usar como GPIO):
 *   PTA0  (34) SWD_CLK        PTA3  (37) SWD_DIO      PTA2 (36) SWO/TRACE
 *   PTA4  (38) NMI_b -> pull-up 10k obligatorio
 *   PTA18 (50) EXTAL0 / PTA19 (51) XTAL0 <- cristal de 16 MHz (ver BOARD_CLOCK_SOURCE)
 *   RESET_b (52) -> pull-up 10k + pulsador
 */

/***** Display de 7 segmentos + LEDs (2x 74HC595 en cascada + 74HC139) *********/
// SPI1 por hardware: el PCS0 hace de latch (RCLK) de los dos 595. Arriba de la tira izquierda del
// modulo (CN1), del lado que mira al bloque del display
#define SR_SPI              SPI1
#define SR_SPI_CLOCK_MASK   SIM_SCGC6_SPI1_MASK
#define PIN_SR_LATCH        PORTNUM2PIN(PE, 4)  // (5) SPI1_PCS0  ALT2 -> RCLK
#define PIN_SR_CLK          PORTNUM2PIN(PE, 2)  // (3) SPI1_SCK   ALT2 -> SRCLK
#define PIN_SR_DATA         PORTNUM2PIN(PE, 1)  // (2) SPI1_SOUT  ALT2 -> SER
// PWM de brillo sobre el enable (/2G) de la mitad del 74HC139 que maneja los digitos
#define PIN_DISP_PWM        PORTNUM2PIN(PE, 6)  // (7) FTM3_CH1   ALT6 -> 139 /2G
#define DISP_PWM_FTM_CH     1u                  // canal de FTM3 de PIN_DISP_PWM
#define DISP_PWM_MUX        6u                  // ALT6
// --- Cableado del display en la placa (simple faz: el orden de las conexiones evita cruces de
// pistas y el firmware lo traduce). herramientas/diseno/check_firmware_pinout.py verifica que todo esto
// coincida con la placa (herramientas/diseno/design.py).
// Cadena: SPI1 -> U4 (digitos y LEDs) -> U3 (segmentos). La palabra de 16 bits sale MSB primero:
// los 8 bits altos terminan en U3 y los 8 bajos en U4 (en cada uno, bit 0 = QA ... bit 7 = QH).
#define BOARD_SR_SEG_SHIFT      8       // segmentos: U3 QA..QH = bits 8..15
// 74HC139: la mitad 1 selecciona el digito (1Y0..1Y3, /1G = PWM) y la mitad 2 el LED (2Y1..2Y3)
#define BOARD_SR_DIG_A          4       // U4 QE -> 74HC139 1A
#define BOARD_SR_DIG_B          3       // U4 QD -> 74HC139 1B
#define BOARD_SR_LED_A          1       // U4 QB -> 74HC139 2A
#define BOARD_SR_LED_B          2       // U4 QC -> 74HC139 2B
#define BOARD_DIGIT_CODE(d)     (3u - (d))  // digito 1 (el de la izquierda) = salida 1Y3 del 139
#define BOARD_LED_CODE(l)       ((l) ? 4u - (l) : 0u)   // LED 1 = salida 2Y3 ... LED 3 = 2Y1; 0 = ninguno
// Para cada digito (1..4), que salida del 595 de segmentos (0 = QA ... 7 = QH) maneja cada
// segmento {a, b, c, d, e, f, g, dp}. Display.c lo traduce con seg7_to_board().
#define BOARD_SEG_WIRING { \
	{ 5, 4, 2, 0, 1, 6, 7, 3 }, \
	{ 6, 7, 0, 2, 3, 5, 4, 1 }, \
	{ 5, 4, 2, 0, 1, 6, 7, 3 }, \
	{ 6, 7, 0, 2, 3, 5, 4, 1 }, \
}

/***** Encoder rotativo (pull-ups internos del K64, activos bajos) **************/
// PTA14..16: tira de abajo del modulo, a la derecha, justo encima de las R serie del encoder.
// Interrupcion del puerto A.
#define PIN_ENC_A           PORTNUM2PIN(PA, 14) // (44)
#define PIN_ENC_B           PORTNUM2PIN(PA, 16) // (46)
#define PIN_ENC_SW          PORTNUM2PIN(PA, 15) // (45)

/***** Lector de banda magnetica (5V -> 3V3 con divisores en placa) *************/
// Fila de afuera de la tira de arriba del modulo (CN2), justo debajo de los divisores de la lectora
#define PIN_CARD_EN         PORTNUM2PIN(PC, 4)  // (76) bajo mientras pasa la tarjeta
#define PIN_CARD_CLK        PORTNUM2PIN(PC, 8)  // (80) dato valido en flanco descendente
#define PIN_CARD_DATA       PORTNUM2PIN(PC, 6)  // (78) activo bajo

/***** Matriz WS2812B 8x8 *******************************************************/
// Abajo a la izquierda del modulo (CN3), del lado del 74HCT245 y del conector de la matriz
#define PIN_MATRIX_DIN      PORTNUM2PIN(PA, 1)  // (35) FTM0_CH6   ALT3 -> 74HCT245 -> DIN
#define MATRIX_FTM_CH       6u                  // canal de FTM0 de PIN_MATRIX_DIN
#define MATRIX_DIN_MUX      3u                  // ALT3
#define PIN_MATRIX_DET      PORTNUM2PIN(PE, 25) // (32) presencia en el conector: esta en la placa, el firmware no la usa

/***** Test points para medir tiempos con el osciloscopio ***********************/
// Arriba a la izquierda del modulo (CN2), junto al test point de GND
#define PIN_TP_ISR          PORTNUM2PIN(PD, 7)  // (100) en alto mientras se atiende una ISR
#define PIN_TP_IDLE         PORTNUM2PIN(PD, 5)  // (98) en alto mientras corre la Idle Task

/***** Mux de los pines *********************************************************/
#define PORT_MUX_ALT2       2u
#define PORT_MUX_ALT3       3u
#define PORT_MUX_ALT4       4u

/*******************************************************************************
 ******************************************************************************/

#endif // _BOARD_H_
