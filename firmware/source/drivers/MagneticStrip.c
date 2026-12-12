/*****************************************************************************
  @file     MagneticStrip.c
  @brief    Lector de banda magnetica (Track 2, ISO 7811-2)
  @author   jpla & jtori
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "MagneticStrip.h"
#include <stddef.h>

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

#define MAX_BITS        320u    // 40 caracteres x 5 bits + ceros de sincronismo
#define CHAR_BITS       5u
#define MAX_CHARS       40u

// Valores de 4 bits de Track 2 (el caracter ASCII es '0' + valor)
#define VAL_SS          0x0Bu   // ';'
#define VAL_FS          0x0Du   // '='
#define VAL_ES          0x0Fu   // '?'

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

static pin_t pinData, pinClock, pinEnable;	// pines de DATA, CLOCK y ENABLE del lector
static callback* pSwipeCallback;			// a quien avisar cuando termina una pasada

// Escritas solo por la ISR mientras capturing == true
static uint8_t bits[MAX_BITS];
static volatile uint16_t bitCount;
static volatile bool capturing;
static volatile bool busy;          // hay una pasada sin procesar: no se captura otra
static volatile bool intEnabled;    // MagBandEnableInt(): con false se ignoran las pasadas
static uint8_t lastError;

/*******************************************************************************
 *                                  PROTOTIPOS
 ******************************************************************************/

static void isrEnable(void *user_data);
static void isrClock(void *user_data);
static uint8_t decode(bool reverse, char id[ID_DIGITS]);
static uint8_t bitAt(uint16_t i, bool reverse);

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

void MagBandInit(pin_t pin_data, pin_t pin_clk, pin_t pin_en, callback* pCallback)
{
	pinData = pin_data;
	pinClock = pin_clk;
	pinEnable = pin_en;
	pSwipeCallback = pCallback;
	capturing = false;
	busy = false;
	intEnabled = true;
	bitCount = 0u;
	lastError = MAG_OK;

	gpioMode(pinEnable, INPUT_PULLUP);
	gpioMode(pinData, INPUT_PULLUP);
	gpioMode(pinClock, INPUT_PULLUP);

	gpioSetupISR(pinEnable, FLAG_INT_EDGE, isrEnable, NULL);		// ENABLE: ambos flancos
	gpioSetupISR(pinClock, FLAG_INT_NEGEDGE, isrClock, NULL);		// CLOCK: dato valido al bajar
}

bool MagBandGetStatus(void)
{
	return busy;
}

void MagBandEnableInt(bool enableInt)
{
	intEnabled = enableInt;
}

bool bandaMag_getID(char* out8)
{
	// Primero en el sentido de lectura; si falla, la tarjeta se paso al reves
	lastError = decode(false, out8);
	if ((lastError != MAG_OK) && (decode(true, out8) == MAG_OK))
	{
		lastError = MAG_OK;
	}
	out8[ID_DIGITS] = '\0';
	return lastError == MAG_OK;
}

uint8_t bandaMag_getError(void)
{
	return lastError;
}

void bandaMag_reset(void)
{
	busy = false;
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

static void isrEnable(void *user_data)
{
	if (!gpioRead(pinEnable))
	{
		// Empieza una pasada
		if (!busy && intEnabled)
		{
			bitCount = 0u;
			capturing = true;
		}
	}
	else if (capturing)
	{
		// Termino la pasada
		capturing = false;
		busy = true;
		pSwipeCallback(NULL);
	}
}

static void isrClock(void *user_data)
{
	if (capturing && (bitCount < MAX_BITS))
	{
		bits[bitCount++] = gpioRead(pinData) ? 0u : 1u;    // DATA es activo bajo
	}
}

static uint8_t bitAt(uint16_t i, bool reverse)
{
	return reverse ? bits[bitCount - 1u - i] : bits[i];
}

/*
 * Formato Track 2: caracteres de 5 bits (4 de dato LSB primero + paridad impar).
 * ;PAN=datos adicionales?LRC
 * El LRC es el XOR de los 4 bits de dato de todos los caracteres desde SS
 * hasta ES inclusive, con su propio bit de paridad impar.
 */
static uint8_t decode(bool reverse, char id[ID_DIGITS])
{
	uint16_t n = bitCount;
	uint16_t pos = 0u;

	// Buscar el Start Sentinel: 1101 0 (LSB primero) = 0x0B con paridad 0
	while ((pos + CHAR_BITS) <= n)
	{
		if (bitAt(pos, reverse) && bitAt(pos + 1u, reverse) && !bitAt(pos + 2u, reverse) &&
			bitAt(pos + 3u, reverse) && !bitAt(pos + 4u, reverse))
		{
			break;
		}
		pos++;
	}
	if ((pos + CHAR_BITS) > n)
	{
		return MAG_ERR_NO_SS;
	}

	uint8_t lrc = 0u;
	uint8_t panLen = 0u;
	bool inPan = true;
	bool foundFs = false;

	for (uint8_t c = 0; c < MAX_CHARS; c++)
	{
		if ((pos + CHAR_BITS) > n)
		{
			return MAG_ERR_FORMAT;
		}

		uint8_t val = 0u;
		uint8_t ones = 0u;
		for (uint8_t b = 0; b < CHAR_BITS; b++)
		{
			uint8_t bit = bitAt(pos + b, reverse);
			ones += bit;
			if (b < 4u)
			{
				val |= (uint8_t)(bit << b);
			}
		}
		pos += CHAR_BITS;

		if ((ones & 1u) == 0u)
		{
			return MAG_ERR_PARITY;
		}

		if (c == 0u)
		{
			lrc = val;          // SS
			continue;
		}

		if (val == VAL_ES)
		{
			lrc ^= val;
			// El caracter siguiente es el LRC
			if ((pos + CHAR_BITS) > n)
			{
				return MAG_ERR_FORMAT;
			}
			uint8_t lrcRead = 0u;
			uint8_t lrcOnes = 0u;
			for (uint8_t b = 0; b < CHAR_BITS; b++)
			{
				uint8_t bit = bitAt(pos + b, reverse);
				lrcOnes += bit;
				if (b < 4u)
				{
					lrcRead |= (uint8_t)(bit << b);
				}
			}
			if (((lrcOnes & 1u) == 0u) || (lrcRead != lrc))
			{
				return MAG_ERR_LRC;
			}
			if (!foundFs)
			{
				return MAG_ERR_FORMAT;
			}
			return (panLen >= ID_DIGITS) ? MAG_OK : MAG_ERR_SHORT_PAN;
		}

		lrc ^= val;

		if (val == VAL_FS)
		{
			inPan = false;
			foundFs = true;
		}
		else if (val > 9u)
		{
			return MAG_ERR_FORMAT;  // solo digitos entre SS y ES (salvo FS)
		}
		else if (inPan)
		{
			if (panLen < ID_DIGITS)
			{
				id[panLen] = (char)('0' + val);
			}
			panLen++;
		}
	}
	return MAG_ERR_FORMAT;
}
