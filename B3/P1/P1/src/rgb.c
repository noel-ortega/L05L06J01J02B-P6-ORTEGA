#include "rgb.h"
#include "principal.h"
#include "cmsis_os2.h"
#include "stm32f4xx_hal.h"

static osThreadId_t tid_RGB = NULL;

static void RGB_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOD_CLK_ENABLE();

    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    /* R = PD13, G = PD12, B = PD11 (mbed app board) */
    GPIO_InitStruct.Pin = GPIO_PIN_13; /* Rojo */
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_12; /* Verde */
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_11; /* Azul */
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* Activo a nivel bajo: SET apaga, RESET enciende */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_11, GPIO_PIN_SET);
}

static void RGB_Apagar_Todo(void)
{
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_11, GPIO_PIN_SET);
}

static void Thread_RGB(void *argument)
{
    (void)argument;
    GPIO_PinState estado = GPIO_PIN_SET; /* Apagado */
    Modo_Sistema_t modo_anterior = MODO_NORMAL;

    RGB_GPIO_Init();

    while (1)
    {
        Modo_Sistema_t modo_actual = modo_sistema;

        if (modo_actual != modo_anterior)
        {
            RGB_Apagar_Todo();
            estado = GPIO_PIN_SET;
            modo_anterior = modo_actual;
        }

        if (modo_actual == MODO_CONFIG)
        {
            /* Azul (PD11) cada 300 ms; Rojo (PD13) y Verde (PD12) apagados */
            HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_SET);
            HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);
						HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_11);
            osDelay(300);
        }
        else if (modo_actual == MODO_REPOSO)
        {
            /* Rojo (PD13) cada 1000 ms; Verde (PD12) y Azul (PD11) apagados */
            HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);
            HAL_GPIO_WritePin(GPIOD, GPIO_PIN_11, GPIO_PIN_SET);
						HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_13);
            osDelay(1000);
        }
				else
				{
						/* Modo medida (MODO_NORMAL): verde (PD12) encendido fijo; rojo y azul apagados */
						HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_SET);
						HAL_GPIO_WritePin(GPIOD, GPIO_PIN_11, GPIO_PIN_SET);
						HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_12);
						osDelay(500);
				}
			}
	}


int32_t Init_Thread_RGB(void)
{
    const osThreadAttr_t attr_rgb = {
        .name = "Thread_RGB",
        .stack_size = 512U
    };

    tid_RGB = osThreadNew(Thread_RGB, NULL, &attr_rgb);
    if (tid_RGB == NULL)
    {
        return -1;
    }

    return 0;
}