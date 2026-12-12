/*****************************************************************************
  @file     Segurity.h
  @brief    Encargado de la seguridad del dispositivo: usuarios, PIN y ocupacion
  @author   jpla
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _SEGURITY_H_
#define _SEGURITY_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>

/*
 * Mismas funciones que en el TP1 (IDSentinel, Alohomora, UserNumber) y lo que agrega
 * el TPF: piso de cada usuario, quien esta adentro, altas y bajas, y los datos que se
 * guardan en flash. Igual que UserNumber() del TP1, los usuarios se identifican con
 * un numero que empieza en 1; 0 = no existe.
 *
 * Solo la tarea de aplicacion usa este modulo, asi que no necesita proteccion.
 * Para guardar en flash se le pasa una copia a StorageSave().
 */

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define ID_MAX_LENGTH 8
#define PIN_MIN_LENGTH 4
#define PIN_MAX_LENGTH 5
#define FLOORS 3
#define USERS_PER_FLOOR 4
#define MAX_USERS (1 + FLOORS * USERS_PER_FLOOR)	// MASTER + 4 por piso
#define NO_USER 0

/*******************************************************************************
 *                                ENUMERACIONES
 ******************************************************************************/
enum permissions
{
	MASTER,		// administrador: entra al menu de administracion, no cuenta en la ocupacion
	USER,		// usuario comun de un piso
	SERVICE		// (reservado)
};

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
typedef struct {
	char ID[ID_MAX_LENGTH];		// digitos ASCII, sin terminador
	char PIN[PIN_MAX_LENGTH];	// 4 o 5 digitos, sin terminador
	uint8_t pinLength;			// 0 = lugar libre
	uint8_t permissions;
	uint8_t floor;				// 1..3 (0 para MASTER)
	uint8_t inside;				// 1 = esta dentro del edificio
	uint8_t reserved;
} user_t;

// Todo lo que se guarda en flash
typedef struct {
	user_t users[MAX_USERS];
	uint8_t displayBright;
	uint8_t matrixBright;
	uint8_t reserved[2];
} persist_t;

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
// --- Las del TP1 (pID y pPIN son strings terminados en '\0')
bool IDSentinel(const char* pID);					// true si el ID existe
bool Alohomora(const char* pID, const char* pPIN);	// true si el PIN es el de ese ID
uint8_t UserNumber(const char* pID);				// numero de usuario (1..), 0 si no existe

// --- Datos persistentes
void SegurityLoadDefaults(void);			// usuarios pregrabados (config.h)
persist_t* SegurityGetData(void);
void SeguritySanitize(void);				// corrige valores fuera de rango despues de leer la flash

// --- Administracion
uint8_t SegurityAddUser(uint8_t floor, const char* pID, const char* pPIN);	// devuelve el numero o 0
bool SegurityDeleteUser(uint8_t userNumber);		// el MASTER no se puede borrar
bool SegurityChangePIN(uint8_t userNumber, const char* pPIN);

// --- Consultas
uint8_t SegurityGetPermissions(uint8_t userNumber);
uint8_t SegurityGetFloor(uint8_t userNumber);
const char* SegurityGetID(uint8_t userNumber);		// 8 digitos, sin terminador
uint8_t SegurityRegistered(uint8_t floor);			// usuarios dados de alta en el piso (1..3)
uint8_t SegurityNthOnFloor(uint8_t floor, uint8_t n);	// n-esimo usuario del piso (desde 0), 0 si no hay

// --- Ocupacion
bool SegurityIsInside(uint8_t userNumber);
bool SegurityToggleInside(uint8_t userNumber);		// devuelve true si ahora esta adentro
uint8_t SegurityOccupancy(uint8_t floor);			// personas adentro del piso (1..3)
void SegurityResetOccupancy(void);

#endif // _SEGURITY_H_
