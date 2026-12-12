/*****************************************************************************
  @file     Flash.h
  @brief    Borrado y programacion de la flash interna (FTFE) desde una tarea
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _FLASH_H_
#define _FLASH_H_

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include <stdint.h>
#include <stdbool.h>

/*
 * El MK64FN1M0 tiene dos bloques de flash de 512 KB. El programa vive en el
 * bloque 0, asi que se puede borrar/programar el bloque 1 mientras el CPU
 * sigue ejecutando (read-while-write entre bloques).
 *
 * Cada comando se lanza y la tarea se bloquea en un semaforo que postea la
 * interrupcion de "comando terminado" (CCIF). No hay espera activa.
 */

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define FLASH_SECTOR_SIZE   4096u
#define FLASH_PHRASE_SIZE   8u
#define FLASH_BLOCK1_START  0x00080000u

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
void FlashInit(void);

// addr tiene que estar alineada a sector y pertenecer al bloque 1
bool FlashEraseSector(uint32_t addr);

// addr alineada a 8 bytes, len multiplo de 8
bool FlashProgram(uint32_t addr, const void *data, uint32_t len);

#endif // _FLASH_H_
