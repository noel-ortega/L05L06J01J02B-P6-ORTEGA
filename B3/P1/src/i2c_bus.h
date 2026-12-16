#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stdint.h>
#include "cmsis_os2.h"

/* ====================== OPERACIONES ====================== */

typedef enum
{
    I2C_OP_READ,
    I2C_OP_WRITE
} I2C_Operacion_t;

/* ====================== SENSORES ====================== */

typedef enum
{
    SENSOR_LM75B,
    SENSOR_INA226
} I2C_Sensor_t;

/* ====================== COMANDOS ====================== */

typedef enum
{
    CMD_TEMPERATURA,
    CMD_TENSION,
    CMD_CORRIENTE,
    CMD_CONFIGURACION,
    CMD_CALIBRACION
} I2C_Comando_t;

/* ====================== ESTRUCTURA DE PETICIONES ====================== */

typedef struct
{
    I2C_Operacion_t operacion;
    I2C_Sensor_t sensor;
    I2C_Comando_t comando;
    uint16_t dato;

} MSGQUEUE_I2C_Peticion_t;

/* ====================== ESTRUCTURA DE RESULTADOS ====================== */

typedef struct
{
    I2C_Sensor_t sensor;
    I2C_Comando_t comando;
    float medida;
    int32_t estado;

} MSGQUEUE_I2C_Resultado_t;

/* ====================== COLAS DE MENSAJES ====================== */

extern osMessageQueueId_t mid_I2C_Peticion;
extern osMessageQueueId_t mid_I2C_Resultado;

/* ====================== PROTOTIPOS ====================== */

int Init_Thread_I2C(void);

#endif