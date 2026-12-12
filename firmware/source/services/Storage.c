/*****************************************************************************
  @file     Storage.c
  @brief    Persistencia de datos en flash con una tarea de baja prioridad
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "Storage.h"
#include "tasks.h"
#include "drivers/Flash.h"
#include <os.h>
#include "os_time.h"
#include <string.h>

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

#define SECTOR_A            0x000FE000u
#define SECTOR_B            0x000FF000u
#define STORAGE_MAGIC       0x54504632u     // "TPF2"
#define COALESCE_MS         300u

/*******************************************************************************
 *                                   OBJETOS
 ******************************************************************************/

typedef struct {
	uint32_t magic;
	uint32_t seq;
	uint32_t size;
	uint32_t crc;           // CRC32 de los datos
} header_t;

typedef struct {
	header_t hdr;
	uint8_t data[STORAGE_MAX_SIZE];
} record_t;

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

static OS_TCB storageTCB;
static CPU_STK storageStk[TASK_STORAGE_STK_SIZE];

static OS_MUTEX shadowMutex;
static uint8_t shadow[STORAGE_MAX_SIZE];    // ultima copia pedida por la aplicacion
static uint32_t shadowSize;

static record_t writeBuf __attribute__((aligned(8)));
static uint32_t lastSeq;
static uint32_t lastSector;

/*******************************************************************************
 *                                  PROTOTIPOS
 ******************************************************************************/

static void storageTask(void *p_arg);
static uint32_t crc32(const uint8_t *data, uint32_t len);
static bool sectorValid(uint32_t addr);

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

void StorageInit(void)
{
	OS_ERR err;
	FlashInit();
	OSMutexCreate(&shadowMutex, "Storage", &err);
	OSTaskCreate(&storageTCB, "Storage", storageTask, NULL, TASK_STORAGE_PRIO,
				 storageStk, TASK_STK_LIMIT(TASK_STORAGE_STK_SIZE), TASK_STORAGE_STK_SIZE,
				 0u, 0u, NULL, OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &err);
}

bool StorageLoad(void *data, uint32_t size)
{
	bool validA = sectorValid(SECTOR_A);
	bool validB = sectorValid(SECTOR_B);
	const record_t *a = (const record_t *)SECTOR_A;
	const record_t *b = (const record_t *)SECTOR_B;
	const record_t *best = NULL;

	if (validA && validB)
	{
		best = ((int32_t)(a->hdr.seq - b->hdr.seq) > 0) ? a : b;
	}
	else if (validA)
	{
		best = a;
	}
	else if (validB)
	{
		best = b;
	}

	if ((best == NULL) || (best->hdr.size != size))
	{
		lastSeq = 0u;
		lastSector = SECTOR_B;      // la primera escritura va al A
		return false;
	}

	memcpy(data, best->data, size);
	lastSeq = best->hdr.seq;
	lastSector = (uint32_t)best;
	return true;
}

void StorageSave(const void *data, uint32_t size)
{
	OS_ERR err;
	if (size > STORAGE_MAX_SIZE)
	{
		return;
	}
	OSMutexPend(&shadowMutex, 0u, OS_OPT_PEND_BLOCKING, NULL, &err);
	memcpy(shadow, data, size);
	shadowSize = size;
	OSMutexPost(&shadowMutex, OS_OPT_POST_NONE, &err);

	OSTaskSemPost(&storageTCB, OS_OPT_POST_NONE, &err);
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

static void storageTask(void *p_arg)
{
	OS_ERR err;

	for (;;)
	{
		OSTaskSemPend(0u, OS_OPT_PEND_BLOCKING, NULL, &err);

		// Juntar los pedidos que lleguen enseguida (ej: varios cambios en un menu)
		OSTimeDly(MS_TO_TICKS(COALESCE_MS), OS_OPT_TIME_DLY, &err);
		OSTaskSemSet(&storageTCB, 0u, &err);

		OSMutexPend(&shadowMutex, 0u, OS_OPT_PEND_BLOCKING, NULL, &err);
		uint32_t size = shadowSize;
		memset(&writeBuf, 0xFF, sizeof(writeBuf));
		memcpy(writeBuf.data, shadow, size);
		OSMutexPost(&shadowMutex, OS_OPT_POST_NONE, &err);

		writeBuf.hdr.magic = STORAGE_MAGIC;
		writeBuf.hdr.seq = lastSeq + 1u;
		writeBuf.hdr.size = size;
		writeBuf.hdr.crc = crc32(writeBuf.data, size);

		uint32_t sector = (lastSector == SECTOR_A) ? SECTOR_B : SECTOR_A;
		uint32_t len = (sizeof(header_t) + size + FLASH_PHRASE_SIZE - 1u) & ~(FLASH_PHRASE_SIZE - 1u);

		if (FlashEraseSector(sector) && FlashProgram(sector, &writeBuf, len))
		{
			lastSeq = writeBuf.hdr.seq;
			lastSector = sector;
		}
	}
}

static bool sectorValid(uint32_t addr)
{
	const record_t *r = (const record_t *)addr;
	if ((r->hdr.magic != STORAGE_MAGIC) || (r->hdr.size > STORAGE_MAX_SIZE))
	{
		return false;
	}
	return crc32(r->data, r->hdr.size) == r->hdr.crc;
}

static uint32_t crc32(const uint8_t *data, uint32_t len)
{
	uint32_t crc = 0xFFFFFFFFu;
	for (uint32_t i = 0; i < len; i++)
	{
		crc ^= data[i];
		for (uint8_t k = 0; k < 8u; k++)
		{
			crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
		}
	}
	return ~crc;
}
