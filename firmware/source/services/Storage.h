/*****************************************************************************
  @file     Storage.h
  @brief    Persistencia de datos en flash con una tarea de baja prioridad
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _STORAGE_H_
#define _STORAGE_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>

/*
 * Se usan dos sectores de 4 KB al final de la flash (A/B). Cada escritura va al
 * sector mas viejo con un numero de secuencia y un CRC32. Al arrancar se toma
 * el sector valido con la secuencia mas alta: si se corta la luz en medio de
 * una escritura, queda la version anterior intacta.
 *
 * StorageSave() solo copia los datos a un buffer compartido (protegido con
 * un mutex) y despierta a la tarea de almacenamiento, que espera un momento
 * para juntar varios cambios seguidos y despues borra y programa la flash.
 */

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define STORAGE_MAX_SIZE    1024u

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
void StorageInit(void);

// Lectura al arrancar (antes de que alguien llame a StorageSave)
bool StorageLoad(void *data, uint32_t size);

// No bloquea mas que el tiempo de copiar los datos
void StorageSave(const void *data, uint32_t size);

#endif // _STORAGE_H_
