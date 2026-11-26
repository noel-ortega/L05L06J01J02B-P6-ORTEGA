#include "principal.h"
#include "i2c_bus.h"
#include "cmsis_os2.h"
#include "Driver_I2C.h"

/* ========================= IDENTIFICADORES RTOS ========================= */

static osThreadId_t tid_Principal;

/* ========================= VARIABLES GLOBALES ========================= */

volatile float temperatura_principal = 0.0f;
volatile float tension_principal = 0.0f;
volatile float corriente_principal = 0.0f;

volatile int32_t estado_principal = -99;

/* ========================= PROTOTIPOS DE FUNCIONES ========================= */

int Init_Thread_Principal(void);
static void Thread_Principal(void *argument);
static int32_t Principal_ReadSensor(I2C_Sensor_t sensor, I2C_Comando_t comando, float *medida);
														 
/* ====================== INICIALIZACION DEL THREAD ====================== */

 int Init_Thread_Principal(void)
{
    tid_Principal = osThreadNew(Thread_Principal, NULL, NULL);

    if (tid_Principal == NULL)
        return -1;

    return 0;
}

/* ====================== SOLICITUD DE MEDIDAS ====================== */

static int32_t Principal_ReadSensor(I2C_Sensor_t sensor,
                             I2C_Comando_t comando,
                             float *medida)
{
    MSGQUEUE_I2C_Peticion_t peticion;
    MSGQUEUE_I2C_Resultado_t resultado;

    // Preparamos la peticion
    peticion.operacion = I2C_OP_READ;
    peticion.sensor = sensor;
    peticion.comando = comando;
    peticion.dato = 0;

    // Enviamos la peticion al hilo I2C
    if (osMessageQueuePut(mid_I2C_Peticion,
                          &peticion,
                          0,
                          osWaitForever) != osOK)
    {
        return ARM_DRIVER_ERROR;
    }

    // Esperamos el resultado del hilo I2C
    if (osMessageQueueGet(mid_I2C_Resultado,
                          &resultado,
                          NULL,
                          osWaitForever) != osOK)
    {
        return ARM_DRIVER_ERROR;
    }

    // Comprobamos que la operacion ha sido correcta
    if (resultado.estado != ARM_DRIVER_OK)
        return resultado.estado;

    // Guardamos la medida recibida
    *medida = resultado.medida;

    return ARM_DRIVER_OK;
}

/* ====================== CUERPO DEL HILO PRINCIPAL ====================== */

static void Thread_Principal(void *argument)
{
    (void)argument;

    float medida;

    while (1)
    {
        // Solicitamos la temperatura
        estado_principal = Principal_ReadSensor(
            SENSOR_LM75B,
            CMD_TEMPERATURA,
            &medida
        );

        if (estado_principal == ARM_DRIVER_OK)
        {
            temperatura_principal = medida;
        }

        // Solicitamos la tension
        estado_principal = Principal_ReadSensor(
            SENSOR_INA226,
            CMD_TENSION,
            &medida
        );

        if (estado_principal == ARM_DRIVER_OK)
        {
            tension_principal = medida;
        }

        // Solicitamos la corriente
        estado_principal = Principal_ReadSensor(
            SENSOR_INA226,
            CMD_CORRIENTE,
            &medida
        );

        if (estado_principal == ARM_DRIVER_OK)
        {
            corriente_principal = medida;
        }

        osDelay(1000);
    }
}