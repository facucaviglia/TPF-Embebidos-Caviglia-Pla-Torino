/*****************************************************************************
  @file     Callback.h
  @brief    Tipo de las funciones de callback de los drivers
  @author   jtori
  @version  2.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef DRIVERS_CALLBACK_H_
#define DRIVERS_CALLBACK_H_

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
// Igual que en el TP1: los drivers reciben punteros a "callback" y les pasan un dato del usuario
typedef void callback(void*);

#endif /* DRIVERS_CALLBACK_H_ */
