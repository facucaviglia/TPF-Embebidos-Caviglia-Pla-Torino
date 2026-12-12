/*****************************************************************************
  @file     Flash.c
  @brief    Borrado y programacion de la flash interna (FTFE) desde una tarea
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "Flash.h"
#include "isr.h"
#include "hardware.h"
#include <os.h>
#include <string.h>

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

#define CMD_PROGRAM_PHRASE  0x07u
#define CMD_ERASE_SECTOR    0x09u

#define CMD_TIMEOUT_TICKS   500u    // el borrado de un sector tarda ~15..115 ms

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

static OS_SEM ccifSem;
static OS_MUTEX flashMutex;

/*******************************************************************************
 *                                  PROTOTIPOS
 ******************************************************************************/

static bool runCommand(void);
static void setAddress(uint32_t addr);
static bool addrIsSafe(uint32_t addr, uint32_t len);

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

void FlashInit(void)
{
	OS_ERR err;
	OSSemCreate(&ccifSem, "Flash CCIF", 0u, &err);
	OSMutexCreate(&flashMutex, "Flash", &err);
	NVIC_ClearPendingIRQ(FTFE_IRQn);
	NVIC_EnableIRQ(FTFE_IRQn);
}

bool FlashEraseSector(uint32_t addr)
{
	OS_ERR err;
	if (!addrIsSafe(addr, FLASH_SECTOR_SIZE) || (addr % FLASH_SECTOR_SIZE))
	{
		return false;
	}

	OSMutexPend(&flashMutex, 0u, OS_OPT_PEND_BLOCKING, NULL, &err);
	FTFE->FCCOB0 = CMD_ERASE_SECTOR;
	setAddress(addr);
	bool ok = runCommand();
	OSMutexPost(&flashMutex, OS_OPT_POST_NONE, &err);
	return ok;
}

bool FlashProgram(uint32_t addr, const void *data, uint32_t len)
{
	OS_ERR err;
	if (!addrIsSafe(addr, len) || (addr % FLASH_PHRASE_SIZE) || (len % FLASH_PHRASE_SIZE))
	{
		return false;
	}

	const uint8_t *src = (const uint8_t *)data;
	bool ok = true;

	OSMutexPend(&flashMutex, 0u, OS_OPT_PEND_BLOCKING, NULL, &err);
	for (uint32_t off = 0; ok && (off < len); off += FLASH_PHRASE_SIZE)
	{
		FTFE->FCCOB0 = CMD_PROGRAM_PHRASE;
		setAddress(addr + off);
		// FCCOB4..7 = bytes 3..0 y FCCOB8..B = bytes 7..4 de la frase
		FTFE->FCCOB4 = src[off + 3u];
		FTFE->FCCOB5 = src[off + 2u];
		FTFE->FCCOB6 = src[off + 1u];
		FTFE->FCCOB7 = src[off + 0u];
		FTFE->FCCOB8 = src[off + 7u];
		FTFE->FCCOB9 = src[off + 6u];
		FTFE->FCCOBA = src[off + 5u];
		FTFE->FCCOBB = src[off + 4u];
		ok = runCommand();
	}
	OSMutexPost(&flashMutex, OS_OPT_POST_NONE, &err);

	return ok && (memcmp((const void *)addr, data, len) == 0);
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

static bool addrIsSafe(uint32_t addr, uint32_t len)
{
	// Solo el bloque 1: nunca tocar el bloque donde corre el programa ni el Flash Config Field
	return (addr >= FLASH_BLOCK1_START) && ((addr + len) <= (FLASH_BLOCK1_START * 2u));
}

static void setAddress(uint32_t addr)
{
	FTFE->FCCOB1 = (uint8_t)(addr >> 16);
	FTFE->FCCOB2 = (uint8_t)(addr >> 8);
	FTFE->FCCOB3 = (uint8_t)(addr);
}

static bool runCommand(void)
{
	OS_ERR err;

	// Limpiar errores de un comando anterior (w1c) y lanzar escribiendo 1 en CCIF
	FTFE->FSTAT = FTFE_FSTAT_ACCERR_MASK | FTFE_FSTAT_FPVIOL_MASK | FTFE_FSTAT_RDCOLERR_MASK;
	OSSemSet(&ccifSem, 0u, &err);
	FTFE->FSTAT = FTFE_FSTAT_CCIF_MASK;
	FTFE->FCNFG |= FTFE_FCNFG_CCIE_MASK;

	OSSemPend(&ccifSem, CMD_TIMEOUT_TICKS, OS_OPT_PEND_BLOCKING, NULL, &err);

	// La cache de flash puede tener datos viejos del sector que modificamos
	FMC->PFB0CR |= FMC_PFB0CR_CINV_WAY(0xFu);

	if (err != OS_ERR_NONE)
	{
		return false;
	}
	return (FTFE->FSTAT & (FTFE_FSTAT_ACCERR_MASK | FTFE_FSTAT_FPVIOL_MASK | FTFE_FSTAT_MGSTAT0_MASK)) == 0u;
}

/*******************************************************************************
 *******************************************************************************
						INTERRUPT SERVICE ROUTINES
 *******************************************************************************
 ******************************************************************************/

void FTFE_IRQHandler(void)
{
	OS_ERR err;
	ISR_Enter();
	// CCIF queda en 1 mientras la flash esta libre: deshabilitamos la IRQ hasta el proximo comando
	FTFE->FCNFG &= ~FTFE_FCNFG_CCIE_MASK;
	OSSemPost(&ccifSem, OS_OPT_POST_1, &err);
	ISR_Exit();
}
