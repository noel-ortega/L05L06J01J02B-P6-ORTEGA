#include "principal.h"
#include "i2c_bus.h"
#include "cmsis_os2.h"
#include "Driver_I2C.h"
#include "lcd.h"
#include <stdio.h>
#include "joystick.h"
#include "clock.h"
#include "pwm.h"
#include "com.h"


/* ========================= IDENTIFICADORES RTOS ========================= */

static osThreadId_t tid_Principal;

/* ========================= VARIABLES GLOBALES ========================= */
typedef enum {
    MODO_NORMAL = 0,
    MODO_CONFIG = 1,
    MODO_REPOSO = 2   
} Modo_Sistema_t;

typedef enum {
    CAMPO_HORAS = 0,
    CAMPO_MINUTOS = 1,
    CAMPO_SEGUNDOS = 2
} Campo_Hora_t;

volatile float temperatura_principal = 0.0f;
volatile float tension_principal = 0.0f;
volatile float corriente_principal = 0.0f;
volatile float corriente_min = 10;
volatile float corriente_max = 0;
volatile float tension_min = 10;
volatile float tension_max = 0;

volatile Modo_Sistema_t modo_sistema = MODO_NORMAL;
static Campo_Hora_t campo_sel = CAMPO_HORAS;
static uint8_t horas_cfg = 0;
static uint8_t minutos_cfg = 0;
static uint8_t segundos_cfg = 0;

volatile int32_t estado_principal = -99;

volatile uint8_t vista = 1;



/* ========================= PROTOTIPOS DE FUNCIONES ========================= */

int Init_Thread_Principal(void);
static void Thread_Principal(void *argument);
static int32_t Principal_ReadSensor(I2C_Sensor_t sensor, I2C_Comando_t comando, float *medida);
static void LCD_EnviarLinea(uint8_t linea, uint8_t *texto);
static int32_t Principal_WriteSensor(I2C_Sensor_t sensor,I2C_Comando_t comando, uint16_t dato);

/* ====================== INICIALIZACION DEL THREAD ====================== */

int Init_Thread_Principal(void)
{
    const osThreadAttr_t attr_principal = {
        .name = "Thread_Principal",
        .stack_size = 1024U
    };

    tid_Principal = osThreadNew(Thread_Principal, NULL, &attr_principal);

    if (tid_Principal == NULL)
        return -1;

    return 0;
}

/*=========================== ENVIO A COLA DEL LCD ====================*/
static void LCD_EnviarLinea(uint8_t linea, uint8_t *texto){
	MSGQUEUE_LCD_t msg;
	if(mid_MsgQueue_LCD == NULL || texto == NULL)
		return;
	
	msg.linea = linea;
	snprintf((uint8_t *)msg.texto, sizeof(msg.texto), "%s", texto);
	msg.texto[sizeof(msg.texto)-1U] = '\0';
	
	osMessageQueuePut(mid_MsgQueue_LCD, &msg, 0, 0);
}

/* ====================== GESTION DEL JOYSTICK ======================*/

static void Procesar_Joystick(const MSGQUEUE_JOY_t *ev)
{
    if (ev == NULL)
    {
        return;
    }

    /* En MODO_REPOSO solo se atiende a pulsación larga de CENTER para volver a MEDIDA */
    if (modo_sistema == MODO_REPOSO)
    {
        if (ev->tipo == JOY_PULSACION_LARGA && ev->tecla == JOY_TECLA_CENTER)
        {
            modo_sistema = MODO_NORMAL;
            (void)Principal_WriteSensor(SENSOR_INA226, CMD_CONFIGURACION, 0x4127U);
        }
        return;
    }

    if (ev->tipo == JOY_PULSACION_LARGA && ev->tecla == JOY_TECLA_CENTER)
    {
        if (modo_sistema != MODO_CONFIG)
        {
            modo_sistema = MODO_CONFIG;
            campo_sel = CAMPO_HORAS;
            horas_cfg = reloj_horas;
            minutos_cfg = reloj_minutos;
            segundos_cfg = reloj_segundos;
        }
        else
        {
            /* Sale de CONFIGURACIÓN y pasa a REPOSO: INA226 a power-down */
            modo_sistema = MODO_REPOSO;
            (void)Principal_WriteSensor(SENSOR_INA226, CMD_CONFIGURACION, 0x4120U);
        }
        return;
    }

    if (ev->tipo == JOY_PULSACION_CORTA)
    {
        if (modo_sistema == MODO_CONFIG)
        {
            switch (ev->tecla)
            {
                case JOY_TECLA_RIGHT:
                    campo_sel = (campo_sel == CAMPO_SEGUNDOS)
                                ? CAMPO_HORAS
                                : (Campo_Hora_t)(campo_sel + 1);
                    break;

                case JOY_TECLA_LEFT:
                    campo_sel = (campo_sel == CAMPO_HORAS)
                                ? CAMPO_SEGUNDOS
                                : (Campo_Hora_t)(campo_sel - 1);
                    break;

                case JOY_TECLA_UP:
                    if (campo_sel == CAMPO_HORAS)
                        horas_cfg = (horas_cfg >= 23U) ? 0U : (uint8_t)(horas_cfg + 1U);
                    else if (campo_sel == CAMPO_MINUTOS)
                        minutos_cfg = (minutos_cfg >= 59U) ? 0U : (uint8_t)(minutos_cfg + 1U);
                    else
                        segundos_cfg = (segundos_cfg >= 59U) ? 0U : (uint8_t)(segundos_cfg + 1U);
                    break;

                case JOY_TECLA_DOWN:
                    if (campo_sel == CAMPO_HORAS)
                        horas_cfg = (horas_cfg == 0U) ? 23U : (uint8_t)(horas_cfg - 1U);
                    else if (campo_sel == CAMPO_MINUTOS)
                        minutos_cfg = (minutos_cfg == 0U) ? 59U : (uint8_t)(minutos_cfg - 1U);
                    else
                        segundos_cfg = (segundos_cfg == 0U) ? 59U : (uint8_t)(segundos_cfg - 1U);
                    break;

                case JOY_TECLA_CENTER:
                    Reloj_Set_Tiempo(horas_cfg, minutos_cfg, segundos_cfg);
                    break;

                default:
                    break;
            }
        }
        else if (modo_sistema == MODO_NORMAL)
        {
            switch (ev->tecla)
            {
                case JOY_TECLA_RIGHT:
                    vista = (vista >= 3U) ? 1U : (uint8_t)(vista + 1U);
                    break;

                case JOY_TECLA_LEFT:
                    vista = (vista <= 1U) ? 3U : (uint8_t)(vista - 1U);
                    break;

                case JOY_TECLA_UP:
                    corriente_max = 0;
                    corriente_min = 0;
                    break;

                case JOY_TECLA_DOWN:
                    tension_max = 0;
                    tension_min = 0;
                    break;

                default:
                    break;
            }
        }
    }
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

static void Thread_Principal(void *argument)
{
    (void)argument;
    MSGQUEUE_JOY_t ev;
    MSGQUEUE_PWM_t mensaje_PWM = {0};
    MSGQUEUE_COM_t mensaje_COM = {0};

    float medida;
    uint8_t buf_l1[40];
    uint8_t buf_l2[40];
    uint32_t ultimo_seg = 0xFFFFFFFFUL;

    Reloj_Reset();

    while (1)
    {
        if (osMessageQueueGet(mid_MsgQueue_Joystick, &ev, NULL, 50) == osOK)
        {
            /* Bip por cada pulsacion del joystick */
            mensaje_PWM.frecuencia = 1000;
            mensaje_PWM.duracion = 100;
            mensaje_PWM.duty_cycle = 50;
            osMessageQueuePut(mid_PWM, &mensaje_PWM, 0, 0);

            Procesar_Joystick(&ev);
        }

        if (modo_sistema == MODO_CONFIG)
        {
            /* En MODO_CONFIG: no se leen sensores ni se envía nada al terminal del PC */
            snprintf((char *)buf_l1, sizeof(buf_l1), "PROGRAMAR HORA");
            snprintf((char *)buf_l2, sizeof(buf_l2), "%02u:%02u:%02u",
                     (unsigned int)horas_cfg,
                     (unsigned int)minutos_cfg,
                     (unsigned int)segundos_cfg);
            LCD_EnviarLinea(1, buf_l1);
            LCD_EnviarLinea(2, buf_l2);
            osDelay(100);
        }
        else if (modo_sistema == MODO_NORMAL)
        {
            if (contador_seg != ultimo_seg)
            {
                ultimo_seg = contador_seg;

                /* Solicitamos la temperatura */
                estado_principal = Principal_ReadSensor(
                    SENSOR_LM75B,
                    CMD_TEMPERATURA,
                    &medida
                );
                if (estado_principal == ARM_DRIVER_OK)
                {
                    temperatura_principal = medida;
                }

                /* Solicitamos la tensión */
                estado_principal = Principal_ReadSensor(
                    SENSOR_INA226,
                    CMD_TENSION,
                    &medida
                );
                if (estado_principal == ARM_DRIVER_OK)
                {
                    tension_principal = medida;
                    if (tension_principal < tension_min)
                    {
                        tension_min = tension_principal;
                    }
                    if (tension_principal > tension_max)
                    {
                        tension_max = tension_principal;
                    }
                }

                /* Solicitamos la corriente */
                estado_principal = Principal_ReadSensor(
                    SENSOR_INA226,
                    CMD_CORRIENTE,
                    &medida
                );
                if (estado_principal == ARM_DRIVER_OK)
                {
                    corriente_principal = medida;
                    if (corriente_principal < corriente_min)
                    {
                        corriente_min = corriente_principal;
                    }
                    if (corriente_principal > corriente_max)
                    {
                        corriente_max = corriente_principal;
                    }
                }

                /* Envio de medidas al PC exclusivamente en MODO_NORMAL */
                snprintf((char *)mensaje_COM.Buf, sizeof(mensaje_COM.Buf),
                         "%02u:%02u:%02u-->I:%.2f mA V:%.2f V\r\n",
                         (unsigned int)reloj_horas,
                         (unsigned int)reloj_minutos,
                         (unsigned int)reloj_segundos,
                         (double)corriente_principal,
                         (double)tension_principal);
                osMessageQueuePut(mid_COM, &mensaje_COM, 0, 0);

                switch (vista)
                {
                    case 1:
                        snprintf((char *)buf_l2, sizeof(buf_l2), "I:%.2fmA V:%.2fV",
                                 corriente_principal,
                                 tension_principal);
                        break;

                    case 2:
                        snprintf((char *)buf_l2, sizeof(buf_l2), "Imax:%.2fm Imin:%.2fm",
                                 corriente_max,
                                 corriente_min);
                        break;

                    case 3:
                        snprintf((char *)buf_l2, sizeof(buf_l2), "Vmax:%.2fV Vmin:%.2fV",
                                 tension_max,
                                 tension_min);
                        break;

                    default:
                        vista = 1;
                        break;
                }

                snprintf((char *)buf_l1, sizeof(buf_l1), "%02u:%02u:%02u T: %.3fC",
                         (unsigned int)reloj_horas,
                         (unsigned int)reloj_minutos,
                         (unsigned int)reloj_segundos,
                         temperatura_principal);

                LCD_EnviarLinea(1, buf_l1);
                LCD_EnviarLinea(2, buf_l2);
            }
        }
				else /* MODO_REPOSO */{
            if (contador_seg != ultimo_seg)
            {
                ultimo_seg = contador_seg;

                if (Principal_ReadSensor(SENSOR_LM75B, CMD_TEMPERATURA, &medida) == ARM_DRIVER_OK)
                {
                    temperatura_principal = medida;
                }

                snprintf((char *)buf_l1, sizeof(buf_l1), "SBM 2026 T:%.3fC",
                         temperatura_principal);
                snprintf((char *)buf_l2, sizeof(buf_l2), "%02u:%02u:%02u",
                         (unsigned int)reloj_horas,
                         (unsigned int)reloj_minutos,
                         (unsigned int)reloj_segundos);

                LCD_EnviarLinea(1, buf_l1);
                LCD_EnviarLinea(2, buf_l2);
            }
        }
    }
}

static int32_t Principal_WriteSensor(I2C_Sensor_t sensor,
                                     I2C_Comando_t comando,
                                     uint16_t dato)
{
    MSGQUEUE_I2C_Peticion_t peticion;
    MSGQUEUE_I2C_Resultado_t resultado;

    peticion.operacion = I2C_OP_WRITE;
    peticion.sensor = sensor;
    peticion.comando = comando;
    peticion.dato = dato;

    if (osMessageQueuePut(mid_I2C_Peticion, &peticion, 0, osWaitForever) != osOK)
        return ARM_DRIVER_ERROR;

    if (osMessageQueueGet(mid_I2C_Resultado, &resultado, NULL, osWaitForever) != osOK)
        return ARM_DRIVER_ERROR;

    return resultado.estado;
}