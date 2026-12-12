/*****************************************************************************
  @file     tasks.h
  @brief    Prioridades y tamanos de stack de todas las tareas del sistema
  @author   Grupo 2
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

#ifndef _TASKS_H_
#define _TASKS_H_

/*
 * Menor numero = mayor prioridad. Tareas del kernel (os_cfg_app.h):
 *   Tick task = 1, Timer task = 9, Stat task = 11, Idle = 31.
 *
 *  Prio  Tarea      Se bloquea en                     Funcion
 *  ----  ---------  --------------------------------  -----------------------------
 *   2    Start      -                                 inicializa todo y se borra
 *   3    Button     OSTaskQPend / OSTimeDly           antirrebote y duracion del pulsador
 *   4    App        OSQPend (cola de eventos)         thread principal: control de acceso del TP1
 *   5    Matrix     OSQPend + OSSemPend (fin de DMA)  thread de visualizacion: ocupacion
 *   8    Storage    OSTaskSemPend + OSSemPend (CCIF)  persistencia en flash
 */

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define TASK_START_PRIO         2u
#define TASK_BUTTON_PRIO        3u
#define TASK_APP_PRIO           4u
#define TASK_MATRIX_PRIO        5u
#define TASK_STORAGE_PRIO       8u

#define TASK_START_STK_SIZE     512u
#define TASK_BUTTON_STK_SIZE    256u
#define TASK_APP_STK_SIZE       768u
#define TASK_MATRIX_STK_SIZE    512u
#define TASK_STORAGE_STK_SIZE   384u

#define TASK_STK_LIMIT(size)    ((size) / 10u)

#endif // _TASKS_H_
