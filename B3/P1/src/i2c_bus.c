#include "i2c_bus.h"
#include "Driver_I2C.h"
#include "cmsis_os2.h"
#include "stm32f4xx_hal.h"
#include <stdbool.h>
/* ========================= DRIVER I2C ========================= */

extern ARM_DRIVER_I2C Driver_I2C1;
static ARM_DRIVER_I2C *I2Cdrv = &Driver_I2C1;

/* ========================= IDENTIFICADORES RTOS ========================= */

static osThreadId_t tid_I2C;

osMessageQueueId_t mid_I2C_Peticion = NULL;
osMessageQueueId_t mid_I2C_Resultado = NULL;

/* ========================= FLAGS ========================= */

#define FLAG_I2C_OK       0x01
#define FLAG_I2C_ERROR    0x02

/* ========================= LM75B ========================= */

#define LM75B_ADDR        0x48
#define LM75B_REG_TEMP    0x00

/* ========================= INA226 ========================= */

#define INA226_ADDR              0x44
#define INA226_REG_CONFIG        0x00
#define INA226_REG_SHUNT_VOLTAGE 0x01
#define INA226_REG_BUS_VOLTAGE   0x02
#define INA226_REG_POWER         0x03
#define INA226_REG_CURRENT       0x04
#define INA226_REG_CALIBRATION   0x05
#define INA226_REG_MANUFACTURER  0xFE
#define INA226_REG_DIE_ID        0xFF

#define INA226_CONFIG_VALUE      0x4127
#define INA226_CAL_VALUE         0x1400

#define INA226_CURRENT_LSB       0.01f
#define INA226_VOLTAGE_LSB       0.00125f

/* ========================= VARIABLES GLOBALES ========================= */

volatile uint32_t ultimo_evento_I2C = 0;
volatile int32_t estado_init_INA226 = -99;

/* ========================= PROTOTIPOS DE FUNCIONES ========================= */

int Init_Thread_I2C(void);
static int32_t I2C_Init(void);
static int32_t I2C_Write(uint8_t addr, uint8_t *data, uint32_t len, bool pending);
static int32_t I2C_Read(uint8_t addr, uint8_t *data, uint32_t len, bool pending);
static int32_t LM75B_ReadTemp(float *temperature);
static int32_t INA226_ReadReg(uint8_t reg, uint16_t *value);
static int32_t INA226_WriteReg(uint8_t reg, uint16_t value);
static int32_t INA226_Init(void);
static int32_t INA226_ReadVoltage(float *voltage);
static int32_t INA226_ReadCurrent(float *current);
static void Thread_I2C(void *argument);
static void I2C_callback(uint32_t event);

/* ====================== INICIALIZACION DEL THREAD ====================== */

int Init_Thread_I2C(void)
{
    // Creamos la cola de peticiones
    mid_I2C_Peticion = osMessageQueueNew(
        4,
        sizeof(MSGQUEUE_I2C_Peticion_t),
        NULL
    );

    if (mid_I2C_Peticion == NULL)
        return -1;

    // Creamos la cola de resultados
    mid_I2C_Resultado = osMessageQueueNew(
        4,
        sizeof(MSGQUEUE_I2C_Resultado_t),
        NULL
    );

    if (mid_I2C_Resultado == NULL)
    {
        osMessageQueueDelete(mid_I2C_Peticion);
        mid_I2C_Peticion = NULL;
        return -1;
    }

    // Creamos el hilo I2C
    tid_I2C = osThreadNew(Thread_I2C, NULL, NULL);

    if (tid_I2C == NULL)
    {
        osMessageQueueDelete(mid_I2C_Peticion);
        osMessageQueueDelete(mid_I2C_Resultado);

        mid_I2C_Peticion = NULL;
        mid_I2C_Resultado = NULL;

        return -1;
    }

    return 0;
}

/* ====================== INICIALIZACION DEL I2C ====================== */

static int32_t I2C_Init(void)
{
    int32_t status;

    status = I2Cdrv->Initialize(I2C_callback);
    if (status != ARM_DRIVER_OK)
        return status;

    status = I2Cdrv->PowerControl(ARM_POWER_FULL);
    if (status != ARM_DRIVER_OK)
        return status;

    status = I2Cdrv->Control(ARM_I2C_BUS_SPEED,
                            ARM_I2C_BUS_SPEED_STANDARD);
    if (status != ARM_DRIVER_OK)
        return status;

    // Recuperacion del bus I2C
    status = I2Cdrv->Control(ARM_I2C_BUS_CLEAR, 0);
    if (status != ARM_DRIVER_OK)
        return status;

    return ARM_DRIVER_OK;
}
/* ====================== FUNCIONES DE LECTURA / ESCRITURA ====================== */

static int32_t I2C_Write(uint8_t addr, uint8_t *data,
                         uint32_t len, bool pending)
{
    int32_t status;
    uint32_t flags;

    osThreadFlagsClear(FLAG_I2C_OK | FLAG_I2C_ERROR);

    status = I2Cdrv->MasterTransmit(addr, data, len, pending);

    if (status != ARM_DRIVER_OK)
    {
        I2Cdrv->Control(ARM_I2C_ABORT_TRANSFER, 0);
        return status;
    }

    flags = osThreadFlagsWait(FLAG_I2C_OK | FLAG_I2C_ERROR,
                              osFlagsWaitAny, 100);

    if (flags != FLAG_I2C_OK)
    {
        I2Cdrv->Control(ARM_I2C_ABORT_TRANSFER, 0);

        if (flags == osFlagsErrorTimeout)
            return ARM_DRIVER_ERROR_TIMEOUT;

        return ARM_DRIVER_ERROR;
    }

    return ARM_DRIVER_OK;
}

static int32_t I2C_Read(uint8_t addr, uint8_t *data,
                        uint32_t len, bool pending)
{
    int32_t status;
    uint32_t flags;

    osThreadFlagsClear(FLAG_I2C_OK | FLAG_I2C_ERROR);

    status = I2Cdrv->MasterReceive(addr, data, len, pending);

    if (status != ARM_DRIVER_OK)
    {
        I2Cdrv->Control(ARM_I2C_ABORT_TRANSFER, 0);
        return status;
    }

    flags = osThreadFlagsWait(FLAG_I2C_OK | FLAG_I2C_ERROR,
                              osFlagsWaitAny, 100);

    if (flags != FLAG_I2C_OK)
    {
        I2Cdrv->Control(ARM_I2C_ABORT_TRANSFER, 0);

        if (flags == osFlagsErrorTimeout)
            return ARM_DRIVER_ERROR_TIMEOUT;

        return ARM_DRIVER_ERROR;
    }

    return ARM_DRIVER_OK;
}

/* ====================== SENSOR DE TEMPERATURA LM75B ====================== */

static int32_t LM75B_ReadTemp(float *temperature)
{
    uint8_t reg = LM75B_REG_TEMP;
    uint8_t data[2];
    int16_t raw;
    int32_t status;

    // Seleccionamos el registro de temperatura
    status = I2C_Write(LM75B_ADDR, &reg, 1, true);

    if (status != ARM_DRIVER_OK)
        return status;

    // Leemos los dos bytes de temperatura
    status = I2C_Read(LM75B_ADDR, data, 2, false);

    if (status != ARM_DRIVER_OK)
        return status;

    // Convertimos los datos recibidos a grados Celsius
    raw = (int16_t)((data[0] << 8) | data[1]);

    *temperature = raw / 256.0f;

    return ARM_DRIVER_OK;
}

/* ====================== SENSOR INA226 ====================== */

static int32_t INA226_ReadReg(uint8_t reg, uint16_t *value)
{
    uint8_t data[2];
    int32_t status;

    // Seleccionamos el registro
    status = I2C_Write(INA226_ADDR, &reg, 1, true);

    if (status != ARM_DRIVER_OK)
        return status;

    // Leemos los dos bytes del registro
    status = I2C_Read(INA226_ADDR, data, 2, false);

    if (status != ARM_DRIVER_OK)
        return status;

    // Juntamos los dos bytes
    *value = ((uint16_t)data[0] << 8) | data[1];

    return ARM_DRIVER_OK;
}

/* ====================== FUNCIÓN DE ESCRITURA DE REGISTROS ====================== */

static int32_t INA226_WriteReg(uint8_t reg, uint16_t value)
{
    uint8_t data[3];

    data[0] = reg;
    data[1] = (uint8_t)(value >> 8);
    data[2] = (uint8_t)(value & 0xFF);

    return I2C_Write(INA226_ADDR, data, 3, false);
}

/* ====================== INICIALIZACION DEL INA226 ====================== */

static int32_t INA226_Init(void)
{
    int32_t status;

    // Configuramos el sensor
    status = INA226_WriteReg(INA226_REG_CONFIG,
                             INA226_CONFIG_VALUE);

    if (status != ARM_DRIVER_OK)
        return status;

    // Calibramos el sensor
    status = INA226_WriteReg(INA226_REG_CALIBRATION,
                             INA226_CAL_VALUE);

    if (status != ARM_DRIVER_OK)
        return status;

    return ARM_DRIVER_OK;
}

/* ====================== LECTURA DE TENSION ====================== */

static int32_t INA226_ReadVoltage(float *voltage)
{
    uint16_t raw;
    int32_t status;

    status = INA226_ReadReg(INA226_REG_BUS_VOLTAGE, &raw);

    if (status != ARM_DRIVER_OK)
        return status;

    *voltage = raw * INA226_VOLTAGE_LSB;

    return ARM_DRIVER_OK;
}

/* ====================== LECTURA DE CORRIENTE ====================== */

static int32_t INA226_ReadCurrent(float *current)
{
    uint16_t raw;
    int32_t status;

    status = INA226_ReadReg(INA226_REG_CURRENT, &raw);

    if (status != ARM_DRIVER_OK)
        return status;

    *current = (int16_t)raw * INA226_CURRENT_LSB;

    return ARM_DRIVER_OK;
}

/* ========================= CUERPO DEL HILO I2C ========================= */

static void Thread_I2C(void *argument)
{
    (void)argument;

    int32_t status;

    MSGQUEUE_I2C_Peticion_t peticion;
    MSGQUEUE_I2C_Resultado_t resultado;

    status = I2C_Init();

    if (status != ARM_DRIVER_OK)
        return;

    estado_init_INA226 = INA226_Init();

    if (estado_init_INA226 != ARM_DRIVER_OK)
        return;

    while (1)
    {
        // Esperamos una peticion del modulo principal
        if (osMessageQueueGet(mid_I2C_Peticion,
                              &peticion,
                              NULL,
                              osWaitForever) == osOK)
        {
            // Preparamos la estructura de respuesta
            resultado.sensor = peticion.sensor;
            resultado.comando = peticion.comando;
            resultado.medida = 0.0f;
            resultado.estado = ARM_DRIVER_ERROR_PARAMETER;

            // Operaciones de lectura
            if (peticion.operacion == I2C_OP_READ)
            {
                switch (peticion.sensor)
                {
                    case SENSOR_LM75B:

                        if (peticion.comando == CMD_TEMPERATURA)
                        {
                            resultado.estado =
                                LM75B_ReadTemp(&resultado.medida);
                        }
                        break;

                    case SENSOR_INA226:

                        switch (peticion.comando)
                        {
                            case CMD_TENSION:

                                resultado.estado =
                                    INA226_ReadVoltage(&resultado.medida);
                                break;

                            case CMD_CORRIENTE:

                                resultado.estado =
                                    INA226_ReadCurrent(&resultado.medida);
                                break;

                            default:
                                break;
                        }
                        break;

                    default:
                        break;
                }
            }

            // Operaciones de escritura
            else if (peticion.operacion == I2C_OP_WRITE)
            {
                if (peticion.sensor == SENSOR_INA226)
                {
                    switch (peticion.comando)
                    {
                        case CMD_CONFIGURACION:

                            resultado.estado = INA226_WriteReg(
                                INA226_REG_CONFIG, peticion.dato);
                            break;

                        case CMD_CALIBRACION:

                            resultado.estado = INA226_WriteReg(
                                INA226_REG_CALIBRATION, peticion.dato);
                            break;

                        default:
                            break;
                    }
                }
            }

            // Enviamos el resultado al modulo principal
            osMessageQueuePut(mid_I2C_Resultado,
                              &resultado,
                              0,
                              osWaitForever);
        }
    }
}

/* ====================== CALLBACK DEL I2C ====================== */

static void I2C_callback(uint32_t event)
{
		ultimo_evento_I2C = event;
    if (event & (ARM_I2C_EVENT_TRANSFER_INCOMPLETE |
                 ARM_I2C_EVENT_ADDRESS_NACK |
                 ARM_I2C_EVENT_ARBITRATION_LOST |
                 ARM_I2C_EVENT_BUS_ERROR))
    {
        osThreadFlagsSet(tid_I2C, FLAG_I2C_ERROR);
    }
    else if (event & ARM_I2C_EVENT_TRANSFER_DONE)
    {
        osThreadFlagsSet(tid_I2C, FLAG_I2C_OK);
    }
}