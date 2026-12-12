/*****************************************************************************
  @file     MatrixView.c
  @brief    Thread de visualizacion: ocupacion del edificio en la matriz 8x8
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "MatrixView.h"
#include "tasks.h"
#include "app/config.h"
#include "drivers/WS2812.h"
#include <os.h>
#include "os_time.h"
#include <string.h>

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

#define MATRIX_W            8u
#define MATRIX_H            8u
#define MATRIX_LEDS         (MATRIX_W * MATRIX_H)

/* Cableado del panel. El LED 0 de la cadena es el de arriba a la izquierda.
   Si el panel es en zigzag (cada fila invertida respecto de la anterior) poner 1. */
#define MATRIX_SERPENTINE   0
#define MATRIX_FLIP_X       0
#define MATRIX_FLIP_Y       0

#define INDICATOR_X0        6u      // columnas 7 y 8

#define FRAME_MS            20u     // 50 cuadros por segundo mientras dura un aviso de las columnas 7-8

/* Duracion de los avisos de las columnas 7-8 (ms). Los de ingreso, egreso y PIN incorrecto
   duran lo mismo que el LED verde y la espera de la aplicacion (config.h). */
#define FB_ID_OK_MS         2000u               // ID reconocido: verde fijo
#define FB_ROW_MS           150u                // ingreso/egreso: una fila cada 150 ms
#define FB_DOOR_MS          CFG_OPEN_MS         // ingreso/egreso: mientras el pestillo esta abierto
#define FB_DENIED_MS        CFG_INVALID_PIN_MS  // PIN o ID incorrecto: rojo titilando
#define FB_DENIED_HALF_MS   250u
#define FB_LOCKED_MS        4000u               // ID bloqueado: rojo lento
#define FB_LOCKED_HALF_MS   500u
#define FB_CARD_ERR_MS      2000u               // tarjeta mal leida: naranja titilando
#define FB_CARD_ERR_HALF_MS 250u
#define FB_SAVED_MS         1000u               // cambio guardado: blanco

#define MATRIX_Q_SIZE       16u

/*******************************************************************************
 *                                   OBJETOS
 ******************************************************************************/

typedef enum {
	CMD_OCCUPANCY,      // a = piso, b = cantidad
	CMD_FEEDBACK,       // a = mv_feedback_t
	CMD_ADMIN,          // a = 1/0
	CMD_BRIGHTNESS,     // a = nivel
} cmd_t;

#define CMD_PACK(c, a, b)   ((void *)(uintptr_t)(((uint32_t)(c)) | ((uint32_t)(a) << 8) | ((uint32_t)(b) << 16)))
#define CMD_TYPE(m)         ((cmd_t)((uintptr_t)(m) & 0xFFu))
#define CMD_A(m)            ((uint8_t)(((uintptr_t)(m) >> 8) & 0xFFu))
#define CMD_B(m)            ((uint8_t)(((uintptr_t)(m) >> 16) & 0xFFu))

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

static OS_TCB matrixTCB;
static CPU_STK matrixStk[TASK_MATRIX_STK_SIZE];
static OS_Q matrixQ;

// Factor de brillo por nivel (sobre 255). El nivel maximo limita la corriente (ver doc).
static const uint8_t brightScale[MV_BRIGHT_MAX + 1u] = { 0u, 6u, 12u, 20u, 32u, 48u, 68u, 96u, 128u };

// Cada piso tiene su color
static const rgb_t floorColor[MV_FLOORS] = {
	{   0u, 120u, 255u },   // piso 1: azul
	{ 190u,   0u, 255u },   // piso 2: violeta
	{ 255u, 110u,   0u },   // piso 3: naranja
};

static const rgb_t BLACK  = {   0u,   0u,   0u };
static const rgb_t WHITE  = { 255u, 255u, 255u };
static const rgb_t GREEN  = {   0u, 255u,   0u };
static const rgb_t RED    = { 255u,   0u,   0u };
static const rgb_t BLUE   = {   0u,  60u, 255u };
static const rgb_t ORANGE = { 255u,  80u,   0u };
static const rgb_t YELLOW = { 255u, 180u,   0u };

// Estado: solo lo toca la tarea de la matriz (no necesita proteccion)
static uint8_t occupancy[MV_FLOORS];
static uint8_t brightness = 5u;
static bool adminMode;

static bool fbActive;
static mv_feedback_t fbKind;
static OS_TICK fbStart;

static rgb_t current[MATRIX_H][MATRIX_W];   // colores sin escalar, lo que se muestra
static rgb_t frame[MATRIX_LEDS];            // en orden de la cadena y con brillo aplicado

/*******************************************************************************
 *                                  PROTOTIPOS
 ******************************************************************************/

static void matrixTask(void *p_arg);
static void post(void *msg);
static void handleCommand(void *msg);
static void buildFloors(void);
static bool drawIndicators(OS_TICK now);
static void fillIndicator(uint8_t rowsFromBottom, rgb_t color);
static void sendFrame(void);
static uint8_t ledIndex(uint8_t x, uint8_t y);

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

void MatrixViewInit(void)
{
	OS_ERR err;
	OSQCreate(&matrixQ, "Matrix Q", MATRIX_Q_SIZE, &err);

	OSTaskCreate(&matrixTCB, "Matrix", matrixTask, NULL, TASK_MATRIX_PRIO,
				 matrixStk, TASK_STK_LIMIT(TASK_MATRIX_STK_SIZE), TASK_MATRIX_STK_SIZE,
				 0u, 0u, NULL, OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &err);
}

void MatrixViewSetOccupancy(uint8_t floor, uint8_t count)
{
	post(CMD_PACK(CMD_OCCUPANCY, floor, count));
}

void MatrixViewFeedback(mv_feedback_t fb)
{
	post(CMD_PACK(CMD_FEEDBACK, fb, 0u));
}

void MatrixViewSetAdmin(bool on)
{
	post(CMD_PACK(CMD_ADMIN, on ? 1u : 0u, 0u));
}

void MatrixViewSetBrightness(uint8_t level)
{
	post(CMD_PACK(CMD_BRIGHTNESS, level, 0u));
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

static void post(void *msg)
{
	OS_ERR err;
	OSQPost(&matrixQ, msg, 0u, OS_OPT_POST_FIFO, &err);
}

static void matrixTask(void *p_arg)
{
	OS_ERR err;
	OS_MSG_SIZE size;
	bool animating = false;

	WS2812Init();

	memset(current, 0, sizeof(current));
	buildFloors();

	for (;;)
	{
		// Sin un aviso en curso la tarea queda bloqueada hasta que llegue un comando
		OS_TICK timeout = animating ? MS_TO_TICKS(FRAME_MS) : 0u;
		void *msg = OSQPend(&matrixQ, timeout, OS_OPT_PEND_BLOCKING, &size, NULL, &err);
		if (err == OS_ERR_NONE)
		{
			handleCommand(msg);
			// Atender juntos los comandos que llegaron en rafaga: un solo cuadro para todos
			for (;;)
			{
				msg = OSQPend(&matrixQ, 0u, OS_OPT_PEND_NON_BLOCKING, &size, NULL, &err);
				if (err != OS_ERR_NONE)
				{
					break;
				}
				handleCommand(msg);
			}
		}

		animating = drawIndicators(OSTimeGet(&err));
		sendFrame();
	}
}

static void handleCommand(void *msg)
{
	OS_ERR err;
	uint8_t a = CMD_A(msg);
	uint8_t b = CMD_B(msg);

	switch (CMD_TYPE(msg))
	{
		case CMD_OCCUPANCY:
			if ((a < MV_FLOORS) && (b <= MV_MAX_PER_FLOOR))
			{
				occupancy[a] = b;
				buildFloors();      // el cambio sale en el cuadro que se manda a continuacion
			}
			break;

		case CMD_FEEDBACK:
			fbKind = (mv_feedback_t)a;
			fbActive = true;
			fbStart = OSTimeGet(&err);
			break;

		case CMD_ADMIN:
			adminMode = (a != 0u);
			break;

		case CMD_BRIGHTNESS:
			if ((a >= MV_BRIGHT_MIN) && (a <= MV_BRIGHT_MAX))
			{
				brightness = a;
			}
			break;

		default:
			break;
	}
}

// Dibuja las columnas de los pisos, cada piso con su color
static void buildFloors(void)
{
	for (uint8_t f = 0; f < MV_FLOORS; f++)
	{
		uint8_t n = occupancy[f];

		for (uint8_t y = 0; y < MATRIX_H; y++)
		{
			// La persona p (0..3) ocupa las filas 7-2p y 6-2p (de abajo hacia arriba)
			uint8_t person = (uint8_t)((MATRIX_H - 1u - y) / 2u);
			rgb_t c = (person < n) ? floorColor[f] : BLACK;
			current[y][2u * f] = c;
			current[y][2u * f + 1u] = c;
		}
	}
}

static void fillIndicator(uint8_t rowsFromBottom, rgb_t color)
{
	for (uint8_t y = 0; y < MATRIX_H; y++)
	{
		bool on = (uint8_t)(MATRIX_H - y) <= rowsFromBottom;
		current[y][INDICATOR_X0] = on ? color : BLACK;
		current[y][INDICATOR_X0 + 1u] = on ? color : BLACK;
	}
}

// Dibuja las columnas 7-8. Devuelve true mientras dura un aviso.
static bool drawIndicators(OS_TICK now)
{
	if (fbActive)
	{
		uint32_t t = TICKS_TO_MS(now - fbStart);   // ms
		bool blink;

		switch (fbKind)
		{
			case MV_FB_ID_OK:
				if (t < FB_ID_OK_MS) { fillIndicator(MATRIX_H, GREEN); return true; }
				break;

			case MV_FB_ENTER:       // se llena de abajo hacia arriba y queda mientras el pestillo esta abierto
				if (t < FB_DOOR_MS)
				{
					uint8_t rows = (uint8_t)((t / FB_ROW_MS) + 1u);
					fillIndicator((rows > MATRIX_H) ? MATRIX_H : rows, GREEN);
					return true;
				}
				break;

			case MV_FB_EXIT:        // arranca lleno y se vacia hasta que se cierra el pestillo
				if (t < FB_DOOR_MS)
				{
					uint32_t left = FB_DOOR_MS - t;
					uint8_t rows = (uint8_t)((left / FB_ROW_MS) + 1u);
					fillIndicator((rows > MATRIX_H) ? MATRIX_H : rows, BLUE);
					return true;
				}
				break;

			case MV_FB_DENIED:      // titila durante la espera del PIN incorrecto
				if (t < FB_DENIED_MS)
				{
					blink = ((t / FB_DENIED_HALF_MS) % 2u) == 0u;
					fillIndicator(blink ? MATRIX_H : 0u, RED);
					return true;
				}
				break;

			case MV_FB_LOCKED:      // parpadeos lentos
				if (t < FB_LOCKED_MS)
				{
					blink = ((t / FB_LOCKED_HALF_MS) % 2u) == 0u;
					fillIndicator(blink ? MATRIX_H : 0u, RED);
					return true;
				}
				break;

			case MV_FB_CARD_ERR:
				if (t < FB_CARD_ERR_MS)
				{
					blink = ((t / FB_CARD_ERR_HALF_MS) % 2u) == 0u;
					fillIndicator(blink ? MATRIX_H : 0u, ORANGE);
					return true;
				}
				break;

			case MV_FB_SAVED:
				if (t < FB_SAVED_MS) { fillIndicator(MATRIX_H, WHITE); return true; }
				break;

			default:
				break;
		}
		fbActive = false;
	}

	// Sin aviso: en modo administrador las columnas quedan amarillas, si no apagadas
	fillIndicator(adminMode ? MATRIX_H : 0u, YELLOW);
	return false;
}

static uint8_t ledIndex(uint8_t x, uint8_t y)
{
#if MATRIX_FLIP_X
	x = (uint8_t)(MATRIX_W - 1u - x);
#endif
#if MATRIX_FLIP_Y
	y = (uint8_t)(MATRIX_H - 1u - y);
#endif
#if MATRIX_SERPENTINE
	if (y & 1u)
	{
		x = (uint8_t)(MATRIX_W - 1u - x);
	}
#endif
	return (uint8_t)(y * MATRIX_W + x);
}

static void sendFrame(void)
{
	uint16_t scale = brightScale[brightness];
	for (uint8_t y = 0; y < MATRIX_H; y++)
	{
		for (uint8_t x = 0; x < MATRIX_W; x++)
		{
			const rgb_t *c = &current[y][x];
			rgb_t *o = &frame[ledIndex(x, y)];
			o->r = (uint8_t)((c->r * scale) / 255u);
			o->g = (uint8_t)((c->g * scale) / 255u);
			o->b = (uint8_t)((c->b * scale) / 255u);
		}
	}
	(void)WS2812Show(frame, MATRIX_LEDS);  // bloquea esta tarea hasta el fin del DMA
}
