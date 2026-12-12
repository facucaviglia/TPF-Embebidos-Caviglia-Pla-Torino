/*****************************************************************************
  @file     MagneticStrip.h
  @brief    Lector de banda magnetica (Track 2, ISO 7811-2)
  @author   jpla & jtori
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _MAGNETICSTRIP_H_
#define _MAGNETICSTRIP_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>
#include "gpio.h"   // pin_t, gpioMode, gpioRead, gpioSetupISR, callback

/*
 * Lector de banda magnetica (Track 2: DATA, CLK, EN), con la misma interfaz que el TP1.
 * - 5 bits por caracter (4 datos LSB primero + 1 paridad impar).
 * - Busca el Start Sentinel ';', el separador '=' y el End Sentinel '?', y valida el LRC.
 * - Devuelve los 8 primeros digitos del PAN en ASCII.
 *
 * Diferencia con el TP1: la ISR de CLOCK solo guarda bits mientras ENABLE esta bajo.
 * Cuando ENABLE sube (termino la pasada) avisa con el callback (contexto de ISR) y deja
 * de capturar hasta bandaMag_reset(), asi el buffer no se pisa mientras se decodifica.
 * La decodificacion (paridad, SS, FS, ES y LRC) se hace fuera de la ISR, en
 * bandaMag_getID(), y si la tarjeta se paso al reves se lee el buffer al reves.
 */

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define ID_DIGITS 8u

/*******************************************************************************
 *                                ENUMERACIONES
 ******************************************************************************/
enum MagStatus
{
	MAG_OK,
	MAG_ERR_NO_SS,			// no se encontro el Start Sentinel
	MAG_ERR_PARITY,
	MAG_ERR_FORMAT,			// falta FS/ES o hay caracteres invalidos
	MAG_ERR_LRC,
	MAG_ERR_SHORT_PAN		// el PAN tiene menos de 8 digitos
};

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
/* Inicializa pines e interrupciones (CLK flanco descendente, EN ambos).
   pCallback se llama desde la ISR cuando termina una pasada. */
void MagBandInit(pin_t pin_data, pin_t pin_clk, pin_t pin_en, callback* pCallback);

bool MagBandGetStatus(void);			// 1 si hay una pasada sin procesar
void MagBandEnableInt(bool enableInt);	// con false se ignoran las pasadas (ej: mientras se ingresa el PIN)

/* Copia los 8 digitos (ASCII) a out8 y agrega '\0' (out8 tiene que tener 9 lugares).
   Devuelve true si la lectura es valida. */
bool bandaMag_getID(char* out8);
uint8_t bandaMag_getError(void);		// MagStatus de la ultima bandaMag_getID()

/* Libera el buffer para una nueva lectura */
void bandaMag_reset(void);

#endif // _MAGNETICSTRIP_H_
