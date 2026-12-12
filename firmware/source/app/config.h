/*****************************************************************************
  @file     config.h
  @brief    Parametros de la aplicacion y usuarios pregrabados
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _CONFIG_H_
#define _CONFIG_H_

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
/***** Tiempos (ms) ************************************************************/
#define CFG_OPEN_MS             5000u   // pestillo abierto (como el cooldown de 5 s del TP1)
#define CFG_INVALID_PIN_MS      3000u   // espera despues de un PIN incorrecto (como en el TP1)
#define CFG_MSG_MS              2500u   // duracion de los mensajes cortos (hasta 4 letras)
#define CFG_INACTIVITY_MS       20000u  // vuelve al inicio si nadie toca nada
#define CFG_ADMIN_INACTIVITY_MS 60000u
#define CFG_LOCK_MS             30000u  // bloqueo de un ID despues de agotar los intentos
#define CFG_MAX_PIN_ATTEMPTS    3u
#define CFG_CPU_REFRESH_MS      500u

/***** Valores por defecto (los que se cargan si la flash esta vacia) **********/
#define CFG_DEFAULT_DISP_BRIGHT     5u
#define CFG_DEFAULT_MATRIX_BRIGHT   4u

/*
 * Usuarios pregrabados: { ID (8 digitos), PIN (4 o 5 digitos), permisos, piso }
 * El MASTER (administrador) no tiene piso y no cuenta en la ocupacion.
 * Los dos usuarios del TP1 (12345678 / 12345 y 37159500 / 1111) siguen igual.
 *
 * TODO: reemplazar los IDs por los 8 primeros digitos de las tarjetas que
 * van a usar en la demo (tarjetas 1-3 piso 1, 4-6 piso 2, 7-9 piso 3).
 * Para leer el numero de una tarjeta: entrar como MASTER -> "ALtA" -> elegir
 * piso -> pasar la tarjeta: el display muestra su ID.
 */
#define CFG_DEFAULT_USERS                               \
	{ "00000000", "1234",  MASTER, 0 },  /* admin */    \
	{ "39372604", "1111",  USER,   1 },  /* tarjeta 1 */\
	{ "06799370", "2222",  USER,   1 },  /* tarjeta 2 */\
	{ "00019741", "33333", USER,   1 },  /* tarjeta 3 */\
	{ "25969879", "4444",  USER,   2 },  /* tarjeta 4 */\
	{ "05056431", "5555",  USER,   2 },  /* tarjeta 5 */\
	{ "37159500", "1111",  USER,   2 },  /* tarjeta 6 (usuario del TP1) */\
	{ "23537157", "7777",  USER,   3 },  /* tarjeta 7 */\
	{ "07091945", "8888",  USER,   3 },  /* tarjeta 8 */\
	{ "12345678", "12345", USER,   3 },  /* tarjeta 9 (usuario del TP1) */

#endif // _CONFIG_H_
