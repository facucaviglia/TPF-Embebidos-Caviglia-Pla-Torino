/*****************************************************************************
  @file     MatrixView.h
  @brief    Thread de visualizacion: ocupacion del edificio en la matriz 8x8
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _MATRIXVIEW_H_
#define _MATRIXVIEW_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>

/*
 * Organizacion de la matriz (columnas 1..8 de izquierda a derecha):
 *   columnas 1-2: piso 1, columnas 3-4: piso 2, columnas 5-6: piso 3
 *   columnas 7-8: indicadores del sistema
 * Cada persona ocupa un bloque de 2 columnas x 2 filas. Se llenan de abajo
 * hacia arriba (maximo 4 personas por piso).
 *
 * Cada piso tiene su color (azul, violeta, naranja). Las columnas 7-8 muestran los
 * avisos del sistema (ID valido, ingreso, egreso, errores) y el modo administrador.
 *
 * Todas las funciones solo encolan un comando para la tarea de la matriz
 * (OSQPost): la tarea que las llama nunca espera al DMA ni a los avisos.
 */

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define MV_FLOORS               3u
#define MV_MAX_PER_FLOOR        4u
#define MV_BRIGHT_MIN           1u
#define MV_BRIGHT_MAX           8u

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
typedef enum {
	MV_FB_ID_OK,        // ID reconocido (verde corto)
	MV_FB_ENTER,        // ingreso: columnas 7-8 se llenan en verde de abajo hacia arriba
	MV_FB_EXIT,         // egreso: columnas 7-8 azules que se vacian
	MV_FB_DENIED,       // PIN o ID incorrecto: rojo parpadeando
	MV_FB_LOCKED,       // ID bloqueado por intentos: rojo lento
	MV_FB_CARD_ERR,     // lectura de tarjeta fallida: naranja
	MV_FB_SAVED,        // cambio guardado: blanco corto
} mv_feedback_t;

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
void MatrixViewInit(void);

void MatrixViewSetOccupancy(uint8_t floor, uint8_t count);    // floor: 0..2
void MatrixViewFeedback(mv_feedback_t fb);
void MatrixViewSetAdmin(bool on);                             // columnas 7-8 amarillas fijas
void MatrixViewSetBrightness(uint8_t level);

#endif // _MATRIXVIEW_H_
