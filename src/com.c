#include "com.h"
#include "Driver_USART.h"
#include <string.h>

/* ================= DEFINICION DE FLAGS ================= */

#define FLAG_USART_OK       0x01
#define FLAG_USART_ERROR    0x02

#define USART_TIMEOUT       200

/* ================= IDENTIFICADORES RTOS ================= */

static osThreadId_t tid_COM;
osMessageQueueId_t mid_COM;

/* ================= DRIVER USART ================= */

extern ARM_DRIVER_USART Driver_USART3;

static ARM_DRIVER_USART *USARTdrv = &Driver_USART3;

/* ================= VARIABLES DE DEPURACION ================= */

volatile uint32_t usart_envios_ok = 0;
volatile uint32_t usart_errores = 0;
volatile int32_t usart_ultimo_error = 0;

/* ================= PROTOTIPOS DE FUNCIONES ================= */

int Init_Thread_COM(void);

static void Thread_COM(void *argument);
static int COM_Init(void);
static int COM_Send(uint8_t *cadena);
static void COM_Callback(uint32_t event);

/* ================= INICIALIZACION DEL THREAD ================= */

int Init_Thread_COM(void)
{
    mid_COM = osMessageQueueNew(4, sizeof(MSGQUEUE_COM_t), NULL);

    if (mid_COM == NULL)
        return -1;

    tid_COM = osThreadNew(Thread_COM, NULL, NULL);

    if (tid_COM == NULL)
        return -1;

    return 0;
}

/* ================= INICIALIZACION DE USART ================= */

static int COM_Init(void)
{
    int32_t status;

    // Inicializar el driver USART
    status = USARTdrv->Initialize(COM_Callback);

    if (status != ARM_DRIVER_OK)
        return -1;

    // Activar el periferico
    status = USARTdrv->PowerControl(ARM_POWER_FULL);

    if (status != ARM_DRIVER_OK)
        return -1;

    // Configurar la comunicacion serie
    status = USARTdrv->Control(
        ARM_USART_MODE_ASYNCHRONOUS |
        ARM_USART_DATA_BITS_8 |
        ARM_USART_PARITY_NONE |
        ARM_USART_STOP_BITS_1 |
        ARM_USART_FLOW_CONTROL_NONE,
        9600
    );

    if (status != ARM_DRIVER_OK)
        return -1;

    // Habilitar el transmisor
    status = USARTdrv->Control(ARM_USART_CONTROL_TX, 1);

    if (status != ARM_DRIVER_OK)
        return -1;

    return 0;
}

/* ================= TRANSMISION DE DATOS USART ================= */

static int COM_Send(uint8_t *cadena)
{
    int32_t status;
    uint32_t flags;
    uint32_t longitud;

    // Calcular la longitud de la cadena
    longitud = strlen((char *)cadena);

    if (longitud == 0)
        return 0;

    // Limpiar flags anteriores
    osThreadFlagsClear(FLAG_USART_OK | FLAG_USART_ERROR);

    // Iniciar la transmision
    status = USARTdrv->Send(cadena, longitud);

    if (status != ARM_DRIVER_OK)
    {
        usart_ultimo_error = status;
        usart_errores++;
        return -1;
    }

    // Esperar la finalizacion del envio
    flags = osThreadFlagsWait(
        FLAG_USART_OK | FLAG_USART_ERROR,
        osFlagsWaitAny,
        USART_TIMEOUT
    );

    // Comprobar errores del RTOS
    if (flags & osFlagsError)
    {
        USARTdrv->Control(ARM_USART_ABORT_SEND, 0);

        usart_ultimo_error = (int32_t)flags;
        usart_errores++;
        return -1;
    }

    // Comprobar errores de transmision
    if (flags & FLAG_USART_ERROR)
    {
        USARTdrv->Control(ARM_USART_ABORT_SEND, 0);

        usart_ultimo_error = -1;
        usart_errores++;
        return -1;
    }

    usart_envios_ok++;

    return 0;
}

/* ================= CUERPO DEL HILO COM ================= */

static void Thread_COM(void *argument)
{
    (void)argument;

    MSGQUEUE_COM_t mensaje;

    if (COM_Init() != 0)
        return;

    while (1)
    {
        if (osMessageQueueGet(mid_COM,
                              &mensaje,
                              NULL,
                              osWaitForever) != osOK)
        {
            continue;
        }

        // Garantizar que la cadena termina en '\0'
        mensaje.Buf[sizeof(mensaje.Buf) - 1] = '\0';

        COM_Send(mensaje.Buf);
    }
}

/* ================= CALLBACK DEL DRIVER USART ================= */

static void COM_Callback(uint32_t event)
{
    if (event & ARM_USART_EVENT_SEND_COMPLETE)
    {
        osThreadFlagsSet(tid_COM, FLAG_USART_OK);
    }

    if (event & ARM_USART_EVENT_TX_UNDERFLOW)
    {
        osThreadFlagsSet(tid_COM, FLAG_USART_ERROR);
    }
}