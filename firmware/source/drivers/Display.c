/*****************************************************************************
  @file     Display.c
  @brief    Driver del display (4 digitos de 7 segmentos + 3 LEDs)
  @author   jtori & jpla
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "Display.h"
#include "SerialEncoder.h"
#include "AsciiToSeg7.h"
#include "board.h"
#include "clock.h"
#include "hardware.h"
#include "os_time.h"
#include <os.h>
#include <string.h>

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

#define SLOT_PERIOD_US      1000u   // 4 digitos x 1 ms -> 250 Hz de refresco

#define PWM_FREQ_HZ         10000u
#define PWM_MOD             (BUS_CLOCK_HZ / PWM_FREQ_HZ - 1u)
#define PWM_CH              DISP_PWM_FTM_CH  // canal de FTM3 del pin del PWM (board.h)

#define ANIM_PERIOD_MS      50u     // paso de las animaciones (timer del OS)
#define BLINK_HALF_STEPS    5u      // 250 ms prendido / 250 ms apagado
#define SCROLL_HOLD_STEPS   12u     // el carrusel espera 600 ms antes de empezar a correr
#define SCROLL_GAP          3u      // espacios entre el final y la vuelta al principio

#define LED_COUNT           3u

/*******************************************************************************
 *                                   OBJETOS
 ******************************************************************************/

typedef struct {
	uint8_t cells[DISPLAY_MAX_TEXT];    // segmentos de cada caracter (con punto ya incluido)
	uint8_t count;                      // cantidad de celdas
	uint8_t offset;                     // primera celda visible (scroll)
	uint8_t blinkMask;
	uint8_t ledMode[LED_COUNT + 1u];    // indice 1..3
	uint8_t brightness;
	uint8_t step;                       // contador de pasos de animacion
	uint8_t hold;                       // pasos que faltan para que arranque el carrusel
	uint8_t carruselSteps;              // pasos de animacion por letra
	bool blinkOn;
} display_state_t;

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

// Duty del enable del 139 para cada nivel (en milesimos). Escala aprox. perceptual.
static const uint16_t brightDuty[DISPLAY_BRIGHT_MAX + 1u] = { 0u, 20u, 45u, 80u, 130u, 200u, 320u, 520u, 1000u };

// Que salida del 595 maneja cada segmento en cada digito (depende del ruteo de la placa)
static const uint8_t segWiring[DISPLAY_DIGITS][8] = BOARD_SEG_WIRING;

static display_state_t ds;
static OS_MUTEX dsMutex;
static OS_TMR animTmr;

/*******************************************************************************
 *                                  PROTOTIPOS
 ******************************************************************************/

static void pwmInit(void);
static void pwmSetPermil(uint16_t permil);
static void render(void);
static void animTick(void *p_tmr, void *p_arg);
static void lock(void);
static void unlock(void);

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

void DisplayInit(void)
{
	OS_ERR err;

	memset(&ds, 0, sizeof(ds));
	ds.brightness = DEFAULT_BRIGHTNESS_LEVEL;
	ds.blinkOn = true;
	ds.carruselSteps = DEFAULT_CARRUSEL_TIME / ANIM_PERIOD_MS;

	OSMutexCreate(&dsMutex, "Display", &err);
	OSTmrCreate(&animTmr, "Display anim", MS_TO_TMR(ANIM_PERIOD_MS), MS_TO_TMR(ANIM_PERIOD_MS),
				OS_OPT_TMR_PERIODIC, (OS_TMR_CALLBACK_PTR)animTick, NULL, &err);

	InitSerialEncoder(SLOT_PERIOD_US);
	pwmInit();
	pwmSetPermil(brightDuty[ds.brightness]);

	OSTmrStart(&animTmr, &err);
}

void WriteDisplay(const char* pData)
{
	lock();
	ds.count = 0u;
	for (const char *c = pData; (*c != '\0') && (ds.count < DISPLAY_MAX_TEXT); c++)
	{
		if ((*c == '.') && (ds.count > 0u) && !(ds.cells[ds.count - 1u] & SEG_DP))
		{
			ds.cells[ds.count - 1u] |= SEG_DP;		// el punto se pega al caracter anterior
		}
		else
		{
			ds.cells[ds.count++] = ascii_to_seg7(*c).bits;
		}
	}
	ds.offset = 0u;
	ds.blinkMask = 0u;
	ds.hold = SCROLL_HOLD_STEPS;
	render();
	unlock();
}

void ClearDisplay(void)
{
	lock();
	ds.count = 0u;
	ds.blinkMask = 0u;
	memset(ds.ledMode, LED_OFF, sizeof(ds.ledMode));
	render();
	unlock();
}

void DisplaySetBlink(uint8_t blinkMask)
{
	lock();
	// Arranca con el digito prendido para que se vea el cambio enseguida
	ds.step = 0u;
	ds.blinkOn = true;
	ds.blinkMask = blinkMask;
	render();
	unlock();
}

void DisplaySetLeds(uint8_t ledNum, uint8_t ledMode)
{
	if ((ledNum >= 1u) && (ledNum <= LED_COUNT))
	{
		lock();
		ds.ledMode[ledNum] = ledMode;
		render();
		unlock();
	}
}

void DisplaySetCarruselTime(uint16_t miliSecs)
{
	uint16_t steps = miliSecs / ANIM_PERIOD_MS;
	ds.carruselSteps = (uint8_t)((steps == 0u) ? 1u : ((steps > 255u) ? 255u : steps));
}

bool DisplaySetBrightnessLevel(uint8_t level)
{
	if ((level < DISPLAY_BRIGHT_MIN) || (level > DISPLAY_BRIGHT_MAX))
	{
		return false;
	}
	lock();
	ds.brightness = level;
	pwmSetPermil(brightDuty[level]);
	unlock();
	return true;
}

uint8_t DisplayGetBrightnessLevel(void)
{
	return ds.brightness;		// lectura de un byte: atomica
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

static void lock(void)
{
	OS_ERR err;
	OSMutexPend(&dsMutex, 0u, OS_OPT_PEND_BLOCKING, NULL, &err);
}

static void unlock(void)
{
	OS_ERR err;
	OSMutexPost(&dsMutex, OS_OPT_POST_NONE, &err);
}

// Arma las 4 palabras del 595 a partir del estado. Llamar con el mutex tomado.
static void render(void)
{
	bool scrolling = ds.count > DISPLAY_DIGITS;
	uint8_t period = ds.count + SCROLL_GAP;

	for (uint8_t d = 0; d < DISPLAY_DIGITS; d++)
	{
		uint8_t seg = 0u;
		uint8_t idx = scrolling ? (uint8_t)((ds.offset + d) % period) : d;
		if (idx < ds.count)
		{
			seg = ds.cells[idx];
		}
		if (!ds.blinkOn && (ds.blinkMask & (1u << d)))
		{
			seg = 0u;
		}

		// El LED k (1..3) se multiplexa en el slot k. El slot 0 no lleva LED.
		uint8_t led = 0u;
		if ((d >= 1u) && (d <= LED_COUNT))
		{
			uint8_t mode = ds.ledMode[d];
			if ((mode == LED_ON) || ((mode == LED_BLINK) && ds.blinkOn))
			{
				led = d;
			}
		}

		seg7_t segments = { .bits = seg };
		seg = seg7_to_board(segments, segWiring[d]);	// cableado de este digito en la placa (board.h)
		WriteSerialSlot(d, (uint16_t)(SR_SEG(seg) | SR_DIGIT(d) | SR_LED(led)));
	}
}

// Corre en la tarea de timers del OS cada 50 ms
static void animTick(void *p_tmr, void *p_arg)
{
	OS_ERR err;

	// Si una tarea esta escribiendo el display salteamos este paso: el callback no debe bloquearse
	OSMutexPend(&dsMutex, 0u, OS_OPT_PEND_NON_BLOCKING, NULL, &err);
	if (err != OS_ERR_NONE)
	{
		return;
	}

	ds.step++;
	if ((ds.step % BLINK_HALF_STEPS) == 0u)
	{
		ds.blinkOn = !ds.blinkOn;
	}
	if (ds.count > DISPLAY_DIGITS)
	{
		if (ds.hold > 0u)
		{
			ds.hold--;
		}
		else if ((ds.step % ds.carruselSteps) == 0u)
		{
			ds.offset = (uint8_t)((ds.offset + 1u) % (ds.count + SCROLL_GAP));
			if (ds.offset == 0u)
			{
				ds.hold = SCROLL_HOLD_STEPS;
			}
		}
	}
	render();

	OSMutexPost(&dsMutex, OS_OPT_POST_NONE, &err);
}

// FTM3_CH1 (PTE6) -> /2G del 74HC139: mientras la salida esta en bajo los digitos pueden encenderse
static void pwmInit(void)
{
	SIM->SCGC3 |= SIM_SCGC3_FTM3_MASK;

	FTM3->MODE = FTM_MODE_WPDIS_MASK;
	FTM3->SC = 0u;
	FTM3->CNTIN = 0u;
	FTM3->CNT = 0u;
	FTM3->MOD = PWM_MOD;
	// Edge aligned, pulsos activos en bajo: bajo desde el reinicio del contador hasta CnV
	FTM3->CONTROLS[PWM_CH].CnSC = FTM_CnSC_MSB_MASK | FTM_CnSC_ELSA_MASK;
	FTM3->CONTROLS[PWM_CH].CnV = 0u;
	FTM3->SC = FTM_SC_CLKS(1u) | FTM_SC_PS(0u);

	gpioSetMux(PIN_DISP_PWM, DISP_PWM_MUX, false);
}

static void pwmSetPermil(uint16_t permil)
{
	// CnV > MOD da 100 % (siempre en bajo). La escritura se aplica al terminar el periodo.
	FTM3->CONTROLS[PWM_CH].CnV = (uint32_t)(PWM_MOD + 1u) * permil / 1000u + ((permil >= 1000u) ? 1u : 0u);
}
