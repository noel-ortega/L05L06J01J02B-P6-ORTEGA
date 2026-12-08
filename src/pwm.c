#include "pwm.h"
#include "stm32f4xx_hal.h"

/* ================= IDENTIFICADORES RTOS ================= */

static osThreadId_t tid_PWM;
osMessageQueueId_t mid_PWM;

/* ================= TEMPORIZADOR HARDWARE ================= */

static TIM_HandleTypeDef htim1;

/* ================= PROTOTIPOS DE FUNCIONES ================= */

int Init_Thread_PWM(void);

static void Thread_PWM(void *argument);

static void PWM_GPIO_Init(void);
static int PWM_TIM_Init(void);

static int PWM_Start(uint32_t frecuencia, uint8_t duty_cycle);
static void PWM_Stop(void);

/* ================= INICIALIZACION DEL THREAD ================= */

int Init_Thread_PWM(void)
{
    mid_PWM = osMessageQueueNew(4, sizeof(MSGQUEUE_PWM_t), NULL);

    if (mid_PWM == NULL)
        return -1;

    tid_PWM = osThreadNew(Thread_PWM, NULL, NULL);

    if (tid_PWM == NULL)
        return -1;

    return 0;
}

/* ================= CUERPO DEL HILO PWM ================= */

static void Thread_PWM(void *argument)
{
    (void)argument;

    MSGQUEUE_PWM_t mensaje;

    PWM_GPIO_Init();

    if (PWM_TIM_Init() != 0)
        return;

    while (1)
    {
        if (osMessageQueueGet(mid_PWM,
                              &mensaje,
                              NULL,
                              osWaitForever) != osOK)
        {
            continue;
        }

        if (PWM_Start(mensaje.frecuencia,
                      mensaje.duty_cycle) != 0)
        {
            continue;
        }

        osDelay(mensaje.duracion);

        PWM_Stop();
    }
}

/* ================= INICIALIZACION DE GPIO ================= */

static void PWM_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    // Habilitar reloj del puerto E
    __HAL_RCC_GPIOE_CLK_ENABLE();

    // Configurar PE9 como TIM1_CH1
    GPIO_InitStruct.Pin = GPIO_PIN_9;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF1_TIM1;

    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);
}

/* ================= INICIALIZACION DE TIM1 ================= */

static int PWM_TIM_Init(void)
{
    TIM_OC_InitTypeDef sConfigOC = {0};

    // Habilitar reloj del temporizador TIM1
    __HAL_RCC_TIM1_CLK_ENABLE();

    // Configuracion del temporizador
    htim1.Instance = TIM1;
    htim1.Init.Prescaler = 167;
    htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim1.Init.Period = 999;
    htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim1.Init.RepetitionCounter = 0;
    htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
        return -1;

    // Configuracion del canal PWM
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 500;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;

    if (HAL_TIM_PWM_ConfigChannel(&htim1,
                                 &sConfigOC,
                                 TIM_CHANNEL_1) != HAL_OK)
        return -1;

    return 0;
}

/* ================= ARRANQUE DE LA SENAL PWM ================= */

static int PWM_Start(uint32_t frecuencia, uint8_t duty_cycle)
{
    uint32_t periodo;
    uint32_t pulso;

    // Comprobar parametros
    if (frecuencia == 0 || duty_cycle > 100)
        return -1;

    // Calcular periodo del contador
    periodo = 1000000 / frecuencia;

    // Comprobar limites del temporizador de 16 bits
    if (periodo == 0 || periodo > 65535)
        return -1;

    // Calcular el ciclo de trabajo
    pulso = (periodo * duty_cycle) / 100;

    // Actualizar los registros ARR y CCR1
    __HAL_TIM_SET_AUTORELOAD(&htim1, periodo - 1);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, pulso);

    // Reiniciar el contador y aplicar los registros
    __HAL_TIM_SET_COUNTER(&htim1, 0);
    htim1.Instance->EGR = TIM_EGR_UG;

    // Arrancar la generacion PWM
    if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK)
        return -1;

    return 0;
}

/* ================= PARADA DE LA SENAL PWM ================= */

static void PWM_Stop(void)
{
    HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
}