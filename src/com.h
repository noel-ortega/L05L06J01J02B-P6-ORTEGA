#ifndef COM_H
#define COM_H

#include "cmsis_os2.h"
#include <stdint.h>

/* ================= ESTRUCTURAS DE MENSAJES ================= */

typedef struct {
    uint8_t Buf[80];
} MSGQUEUE_COM_t;

/* ================= IDENTIFICADORES RTOS ================= */

extern osMessageQueueId_t mid_COM;

/* ================= PROTOTIPOS DE FUNCIONES ================= */

int Init_Thread_COM(void);

#endif