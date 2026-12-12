/*****************************************************************************
  @file     gpio.c
  @brief    Servicios simples de GPIO con interrupciones por pin
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                ENCABEZADOS
 ******************************************************************************/
#include "gpio.h"
#include "hardware.h"
#include "isr.h"

/*******************************************************************************
 *                                    MACROS
 ******************************************************************************/

#define PORT_COUNT      5u
#define PINS_PER_PORT   32u
#define MUX_GPIO        1u

/*******************************************************************************
 *                                   OBJETOS
 ******************************************************************************/

typedef struct {
	callback *fun;
	void *user_data;
} pin_irq_t;

/*******************************************************************************
 *                                  VARIABLES
 ******************************************************************************/

static PORT_Type * const portBase[] = PORT_BASE_PTRS;
static GPIO_Type * const gpioBase[] = GPIO_BASE_PTRS;
static const IRQn_Type portIrq[] = PORT_IRQS;

static pin_irq_t pinIrq[PORT_COUNT][PINS_PER_PORT];

/*******************************************************************************
 *                              FUNCIONES GLOBALES
 ******************************************************************************/

void gpioMode(pin_t pin, uint8_t mode)
{
	PORT_Type *port = portBase[PIN2PORT(pin)];
	GPIO_Type *gpio = gpioBase[PIN2PORT(pin)];
	uint32_t mask = 1u << PIN2NUM(pin);

	uint32_t pcr = port->PCR[PIN2NUM(pin)];
	pcr &= ~(PORT_PCR_MUX_MASK | PORT_PCR_PE_MASK | PORT_PCR_PS_MASK | PORT_PCR_ISF_MASK);
	pcr |= PORT_PCR_MUX(MUX_GPIO);

	switch (mode)
	{
		case INPUT_PULLUP:
			pcr |= PORT_PCR_PE_MASK | PORT_PCR_PS_MASK;
			break;
		case INPUT_PULLDOWN:
			pcr |= PORT_PCR_PE_MASK;
			break;
		default:
			break;
	}
	port->PCR[PIN2NUM(pin)] = pcr;

	if (mode == OUTPUT)
	{
		gpio->PDDR |= mask;
	}
	else
	{
		gpio->PDDR &= ~mask;
	}
}

void gpioSetMux(pin_t pin, uint8_t alt, bool highDrive)
{
	PORT_Type *port = portBase[PIN2PORT(pin)];
	uint32_t pcr = port->PCR[PIN2NUM(pin)];
	pcr &= ~(PORT_PCR_MUX_MASK | PORT_PCR_DSE_MASK | PORT_PCR_IRQC_MASK | PORT_PCR_ISF_MASK);
	pcr |= PORT_PCR_MUX(alt) | PORT_PCR_DSE(highDrive ? 1u : 0u);
	port->PCR[PIN2NUM(pin)] = pcr;
}

void gpioSetupISR(pin_t pin, uint8_t interrupt_mode, callback *pCallback, void *user_data)
{
	uint8_t p = PIN2PORT(pin);
	uint8_t n = PIN2NUM(pin);
	PORT_Type *port = portBase[p];

	CPU_SR_ALLOC();
	CPU_CRITICAL_ENTER();
	pinIrq[p][n].fun = pCallback;
	pinIrq[p][n].user_data = user_data;
	// Escribir ISF en 1 limpia un flag viejo que pudiera haber quedado pendiente
	port->PCR[n] = (port->PCR[n] & ~PORT_PCR_IRQC_MASK) | PORT_PCR_IRQC(interrupt_mode) | PORT_PCR_ISF_MASK;
	CPU_CRITICAL_EXIT();

	if (interrupt_mode != NO_INT)
	{
		NVIC_EnableIRQ(portIrq[p]);
	}
}

void gpioDigitalFilter(pin_t pin, uint8_t widthMs)
{
	PORT_Type *port = portBase[PIN2PORT(pin)];
	uint32_t mask = 1u << PIN2NUM(pin);

	// El filtro solo se puede reconfigurar con todos los pines del puerto deshabilitados
	uint32_t enabled = port->DFER;
	port->DFER = 0u;
	port->DFCR = PORT_DFCR_CS(1u);               // reloj LPO (1 kHz)
	port->DFWR = PORT_DFWR_FILT(widthMs);
	port->DFER = enabled | mask;
}

void gpioWrite(pin_t pin, bool value)
{
	GPIO_Type *gpio = gpioBase[PIN2PORT(pin)];
	if (value)
	{
		gpio->PSOR = 1u << PIN2NUM(pin);
	}
	else
	{
		gpio->PCOR = 1u << PIN2NUM(pin);
	}
}

void gpioToggle(pin_t pin)
{
	gpioBase[PIN2PORT(pin)]->PTOR = 1u << PIN2NUM(pin);
}

bool gpioRead(pin_t pin)
{
	return (gpioBase[PIN2PORT(pin)]->PDIR >> PIN2NUM(pin)) & 1u;
}

void gpioSetFast(pin_t pin)
{
	gpioBase[PIN2PORT(pin)]->PSOR = 1u << PIN2NUM(pin);
}

void gpioClearFast(pin_t pin)
{
	gpioBase[PIN2PORT(pin)]->PCOR = 1u << PIN2NUM(pin);
}

/*******************************************************************************
 *                              FUNCIONES LOCALES
 ******************************************************************************/

// Atiende todos los pines con flag activo del puerto (no solo el primero)
static void portIrqDispatch(uint8_t p)
{
	ISR_Enter();

	PORT_Type *port = portBase[p];
	uint32_t flags = port->ISFR;
	port->ISFR = flags;                 // w1c: limpiamos antes de atender

	while (flags)
	{
		uint8_t n = (uint8_t)__builtin_ctz(flags);
		flags &= flags - 1u;
		if (pinIrq[p][n].fun != NULL)
		{
			pinIrq[p][n].fun(pinIrq[p][n].user_data);
		}
	}

	ISR_Exit();
}

void PORTA_IRQHandler(void) { portIrqDispatch(PA); }
void PORTB_IRQHandler(void) { portIrqDispatch(PB); }
void PORTC_IRQHandler(void) { portIrqDispatch(PC); }
void PORTD_IRQHandler(void) { portIrqDispatch(PD); }
void PORTE_IRQHandler(void) { portIrqDispatch(PE); }
