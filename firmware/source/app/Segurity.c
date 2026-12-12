/*****************************************************************************
  @file     Segurity.c
  @brief    Encargado de la seguridad del dispositivo: usuarios, PIN y ocupacion
  @author   jpla
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include "Segurity.h"
#include "config.h"
#include <string.h>

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
typedef struct {
	const char* ID;
	const char* PIN;
	uint8_t permissions;
	uint8_t floor;
} default_user_t;

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/
static const default_user_t defaultUsers[] = { CFG_DEFAULT_USERS };

static persist_t db;		// usuarios + configuracion (lo que va a la flash)

/*******************************************************************************
 *                                 PROTOTIPOS
 ******************************************************************************/
static user_t* GetUser(uint8_t userNumber);		// NULL si el numero no es un usuario valido
static uint8_t PinLength(const char* pPIN);		// 0 si no son 4 o 5 digitos

/*******************************************************************************
 *                             FUNCIONES DEL TP1
 ******************************************************************************/

bool IDSentinel(const char* pID)
{
	return UserNumber(pID) != NO_USER;
}

bool Alohomora(const char* pID, const char* pPIN)
{
	// llamo a UserNumber para conocer que numero de user es el del ID
	user_t* pUser = GetUser(UserNumber(pID));
	if (pUser == NULL)
	{
		return false;
	}
	// El largo tiene que coincidir: "1234" no abre con "12345" ni al reves
	return (strlen(pPIN) == pUser->pinLength) && (memcmp(pUser->PIN, pPIN, pUser->pinLength) == 0);
}

uint8_t UserNumber(const char* pID)
{
	if (strlen(pID) != ID_MAX_LENGTH)
	{
		return NO_USER;
	}
	for (uint8_t i = 1; i <= MAX_USERS; i++)
	{
		user_t* pUser = GetUser(i);
		if ((pUser != NULL) && (memcmp(pUser->ID, pID, ID_MAX_LENGTH) == 0))
		{
			return i;
		}
	}
	return NO_USER;
}

/*******************************************************************************
 *                             FUNCIONES GLOBALES
 ******************************************************************************/

void SegurityLoadDefaults(void)
{
	memset(&db, 0, sizeof(db));
	for (uint8_t i = 0; (i < sizeof(defaultUsers) / sizeof(defaultUsers[0])) && (i < MAX_USERS); i++)
	{
		user_t* pUser = &db.users[i];
		memcpy(pUser->ID, defaultUsers[i].ID, ID_MAX_LENGTH);
		pUser->pinLength = PinLength(defaultUsers[i].PIN);
		memcpy(pUser->PIN, defaultUsers[i].PIN, pUser->pinLength);
		pUser->permissions = defaultUsers[i].permissions;
		pUser->floor = defaultUsers[i].floor;
	}
	db.displayBright = CFG_DEFAULT_DISP_BRIGHT;
	db.matrixBright = CFG_DEFAULT_MATRIX_BRIGHT;
}

persist_t* SegurityGetData(void)
{
	return &db;
}

void SeguritySanitize(void)
{
	for (uint8_t i = 0; i < MAX_USERS; i++)
	{
		user_t* pUser = &db.users[i];
		bool badPin = (pUser->pinLength < PIN_MIN_LENGTH) || (pUser->pinLength > PIN_MAX_LENGTH);
		bool badPerm = (pUser->permissions != MASTER) && (pUser->permissions != USER);
		bool badFloor = (pUser->permissions == USER) && ((pUser->floor < 1u) || (pUser->floor > FLOORS));
		if (badPin || badPerm || badFloor)
		{
			memset(pUser, 0, sizeof(*pUser));
		}
		if (pUser->permissions == MASTER)
		{
			pUser->floor = 0u;
			pUser->inside = 0u;
		}
		pUser->inside = pUser->inside ? 1u : 0u;
	}
	if ((db.displayBright < 1u) || (db.displayBright > 8u))
	{
		db.displayBright = CFG_DEFAULT_DISP_BRIGHT;
	}
	if ((db.matrixBright < 1u) || (db.matrixBright > 8u))
	{
		db.matrixBright = CFG_DEFAULT_MATRIX_BRIGHT;
	}
}

uint8_t SegurityAddUser(uint8_t floor, const char* pID, const char* pPIN)
{
	uint8_t len = PinLength(pPIN);
	if ((floor < 1u) || (floor > FLOORS) || (SegurityRegistered(floor) >= USERS_PER_FLOOR) ||
		(strlen(pID) != ID_MAX_LENGTH) || IDSentinel(pID) || (len == 0u))
	{
		return NO_USER;
	}
	for (uint8_t i = 0; i < MAX_USERS; i++)
	{
		user_t* pUser = &db.users[i];
		if (pUser->pinLength == 0u)
		{
			memset(pUser, 0, sizeof(*pUser));
			memcpy(pUser->ID, pID, ID_MAX_LENGTH);
			memcpy(pUser->PIN, pPIN, len);
			pUser->pinLength = len;
			pUser->permissions = USER;
			pUser->floor = floor;
			return (uint8_t)(i + 1u);
		}
	}
	return NO_USER;
}

bool SegurityDeleteUser(uint8_t userNumber)
{
	user_t* pUser = GetUser(userNumber);
	if ((pUser == NULL) || (pUser->permissions == MASTER))
	{
		return false;
	}
	memset(pUser, 0, sizeof(*pUser));
	return true;
}

bool SegurityChangePIN(uint8_t userNumber, const char* pPIN)
{
	user_t* pUser = GetUser(userNumber);
	uint8_t len = PinLength(pPIN);
	if ((pUser == NULL) || (len == 0u))
	{
		return false;
	}
	memset(pUser->PIN, 0, PIN_MAX_LENGTH);
	memcpy(pUser->PIN, pPIN, len);
	pUser->pinLength = len;
	return true;
}

uint8_t SegurityGetPermissions(uint8_t userNumber)
{
	user_t* pUser = GetUser(userNumber);
	return (pUser != NULL) ? pUser->permissions : SERVICE;
}

uint8_t SegurityGetFloor(uint8_t userNumber)
{
	user_t* pUser = GetUser(userNumber);
	return (pUser != NULL) ? pUser->floor : 0u;
}

const char* SegurityGetID(uint8_t userNumber)
{
	user_t* pUser = GetUser(userNumber);
	return (pUser != NULL) ? pUser->ID : "--------";
}

uint8_t SegurityRegistered(uint8_t floor)
{
	uint8_t n = 0u;
	for (uint8_t i = 1; i <= MAX_USERS; i++)
	{
		user_t* pUser = GetUser(i);
		if ((pUser != NULL) && (pUser->permissions == USER) && (pUser->floor == floor))
		{
			n++;
		}
	}
	return n;
}

uint8_t SegurityNthOnFloor(uint8_t floor, uint8_t n)
{
	for (uint8_t i = 1; i <= MAX_USERS; i++)
	{
		user_t* pUser = GetUser(i);
		if ((pUser != NULL) && (pUser->permissions == USER) && (pUser->floor == floor))
		{
			if (n == 0u)
			{
				return i;
			}
			n--;
		}
	}
	return NO_USER;
}

bool SegurityIsInside(uint8_t userNumber)
{
	user_t* pUser = GetUser(userNumber);
	return (pUser != NULL) && pUser->inside;
}

bool SegurityToggleInside(uint8_t userNumber)
{
	user_t* pUser = GetUser(userNumber);
	if ((pUser == NULL) || (pUser->permissions != USER))
	{
		return false;
	}
	pUser->inside = pUser->inside ? 0u : 1u;
	return pUser->inside;
}

uint8_t SegurityOccupancy(uint8_t floor)
{
	uint8_t n = 0u;
	for (uint8_t i = 1; i <= MAX_USERS; i++)
	{
		user_t* pUser = GetUser(i);
		if ((pUser != NULL) && (pUser->permissions == USER) && (pUser->floor == floor) && pUser->inside)
		{
			n++;
		}
	}
	return n;
}

void SegurityResetOccupancy(void)
{
	for (uint8_t i = 0; i < MAX_USERS; i++)
	{
		db.users[i].inside = 0u;
	}
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

static user_t* GetUser(uint8_t userNumber)
{
	if ((userNumber == NO_USER) || (userNumber > MAX_USERS) || (db.users[userNumber - 1u].pinLength == 0u))
	{
		return NULL;
	}
	return &db.users[userNumber - 1u];
}

static uint8_t PinLength(const char* pPIN)
{
	size_t len = strlen(pPIN);
	if ((len < PIN_MIN_LENGTH) || (len > PIN_MAX_LENGTH))
	{
		return 0u;
	}
	for (size_t i = 0; i < len; i++)
	{
		if ((pPIN[i] < '0') || (pPIN[i] > '9'))
		{
			return 0u;
		}
	}
	return (uint8_t)len;
}
