#ifndef PWM_H
#define PWM_H

#include "cmsis_os2.h"
#include <stdint.h>

/* ================= ESTRUCTURAS DE MENSAJES ================= */

typedef struct {
    uint32_t frecuencia;
    uint32_t duracion;
    uint8_t duty_cycle;
} MSGQUEUE_PWM_t;

/* ================= IDENTIFICADORES RTOS ================= */

extern osMessageQueueId_t mid_PWM;

/* ================= PROTOTIPOS DE FUNCIONES ================= */

int Init_Thread_PWM(void);

#endif