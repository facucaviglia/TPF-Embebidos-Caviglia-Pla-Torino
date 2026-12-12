/*****************************************************************************
  @file     encoder.c
  @brief    Driver del encoder
  @author   jtori & jpla
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include "encoder.h"
#include <stddef.h>

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define ENC_FILTER_MS		1u		// filtro digital del puerto: pulsos mas cortos se ignoran
#define STEPS_PER_DETENT	4		// un detent = 4 transiciones (ciclo completo de cuadratura)
#define MIN_STEPS			2		// tolera que se pierda alguna transicion

/*******************************************************************************
 *                                ENUMERACIONES
 ******************************************************************************/
enum StatesEncoder
{
	A0B0,
	A0B1,
	A1B0,
	A1B1	// reposo (detent) con los pull-ups
};

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
typedef struct {
	pin_t pinA;							// entrada A del encoder
	pin_t pinB;							// entrada B del encoder
	uint8_t prevState;					// ultimo estado leido (A << 1 | B)
	int8_t ticks;						// transiciones acumuladas desde el ultimo detent
	encoder_callback_t turnCallback;	// a quien avisar cada paso
} encoder_t;

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/
static encoder_t global_encoder;

/*
 * Tabla de transiciones de cuadratura. Indice: (estado_anterior << 2) | estado_actual.
 * Horario: 11 -> 01 -> 00 -> 10 -> 11 (A baja primero). Los saltos de dos bits
 * (transiciones invalidas) valen 0, asi que un rebote suma +1 y -1 y se cancela.
 */
static const int8_t qdec[16] = {
	 0, -1, +1,  0,
	+1,  0,  0, -1,
	-1,  0,  0, +1,
	 0, +1, -1,  0,
};

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
static void encoder_updated(void* user_data);	// ISR de A y B
static uint8_t getEncoderStatus(void);			// lee A y B

/*******************************************************************************
 *                             FUNCIONES GLOBALES
 ******************************************************************************/

bool EncoderInit(pin_t senA, pin_t senB, encoder_callback_t turnCallback)
{
	global_encoder.pinA = senA;
	global_encoder.pinB = senB;
	global_encoder.turnCallback = turnCallback;

	// sin pull-ups externos en la placa: usamos los internos del K64
	gpioMode(senA, INPUT_PULLUP);
	gpioMode(senB, INPUT_PULLUP);
	gpioDigitalFilter(senA, ENC_FILTER_MS);
	gpioDigitalFilter(senB, ENC_FILTER_MS);

	global_encoder.prevState = getEncoderStatus();
	global_encoder.ticks = 0;

	gpioSetupISR(senA, FLAG_INT_EDGE, encoder_updated, NULL);
	gpioSetupISR(senB, FLAG_INT_EDGE, encoder_updated, NULL);

	return true;
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

static uint8_t getEncoderStatus(void)
{
	return (uint8_t)((gpioRead(global_encoder.pinA) << 1) | gpioRead(global_encoder.pinB));
}

static void encoder_updated(void* user_data)
{
	uint8_t state = getEncoderStatus();
	global_encoder.ticks += qdec[(global_encoder.prevState << 2) | state];
	global_encoder.prevState = state;

	if (state == A1B1)
	{
		// Llego al reposo: si avanzo al menos medio ciclo en un sentido, es un paso
		int8_t steps = global_encoder.ticks;
		global_encoder.ticks = 0;
#if ENC_INVERT
		steps = -steps;
#endif
		if (steps >= MIN_STEPS)
		{
			global_encoder.turnCallback(RIGHT);
		}
		else if (steps <= -MIN_STEPS)
		{
			global_encoder.turnCallback(LEFT);
		}
	}
	else if ((global_encoder.ticks > STEPS_PER_DETENT) || (global_encoder.ticks < -STEPS_PER_DETENT))
	{
		global_encoder.ticks = 0;	// se perdio la sincronizacion: empezar de nuevo
	}
}
