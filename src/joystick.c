#include "cmsis_os2.h"                          // CMSIS RTOS header file
#include "stm32f4xx_hal.h"
#include <stdlib.h> 
#include "joystick.h"
/*----------------------------------------------------------------------------
 *      Thjoy manejará toda la funcionalidad del joystick
 *---------------------------------------------------------------------------*/

/* =========================== FLAGS =========================== */

#define FLAG_JOYSTICK 0x0001U
#define FLAG_TIMER	  0x0002U

/* =================== IDENTIFICADORES RTOS ==================== */

static osThreadId_t tid_Thjoy = NULL;
static osTimerId_t  timer_id = NULL;
osMessageQueueId_t mid_MsgQueue_Joystick = NULL;


/* ================== PROTOTIPOS DE FUNCIONES ================== */

int Init_Thjoy(void);
static void Thread_Joystick(void *argument);
static void Timer_Callback(void *argument);
static void Joystick_GPIO_Init(void);
static Joystick_Tecla_t Leer_Tecla_Activa(void);
static void Enviar_Evento_Joystick(Joystick_Tecla_t tecla, Joystick_Pulsacion_t tipo);

/* ================== INICIALIZACIÓN DEL HILO ================== */

int Init_Thjoy(void){
	mid_MsgQueue_Joystick = osMessageQueueNew(8U, sizeof(MSGQUEUE_JOY_t), NULL);
	if(mid_MsgQueue_Joystick == NULL){
		return -1;
	}
	
	timer_id = osTimerNew(Timer_Callback, osTimerOnce, NULL, NULL);
	if(timer_id == NULL){
		return -1;
	}
	tid_Thjoy = osThreadNew(Thread_Joystick, NULL, NULL);
	if(tid_Thjoy == NULL){
		osTimerDelete(timer_id);
		timer_id = NULL;
		return -1;
	}
	Joystick_GPIO_Init();
	return 0;
}

/* =================== INICIALIZACIÓN GPIO ==================== */

void Joystick_GPIO_Init(void){
	GPIO_InitTypeDef GPIO_InitStruct = {0};
	__HAL_RCC_GPIOB_CLK_ENABLE();
	__HAL_RCC_GPIOE_CLK_ENABLE();
	
	GPIO_InitStruct.Pin = GPIO_PIN_10 | GPIO_PIN_11;
	GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
	GPIO_InitStruct.Pull = GPIO_PULLDOWN;
	HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
	
	GPIO_InitStruct.Pin = GPIO_PIN_12 | GPIO_PIN_14 | GPIO_PIN_15;
	GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
	GPIO_InitStruct.Pull = GPIO_PULLDOWN;
	HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);
	
	HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}


/*========================= LEER TECLA ======================== */
static Joystick_Tecla_t Leer_Tecla_Activa(void){
	if(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_10) == GPIO_PIN_SET) return JOY_TECLA_UP;
	if(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_11) == GPIO_PIN_SET) return JOY_TECLA_RIGHT;
	if(HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_12) == GPIO_PIN_SET) return JOY_TECLA_DOWN;
	if(HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_14) == GPIO_PIN_SET) return JOY_TECLA_LEFT;
	if(HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_15) == GPIO_PIN_SET) return JOY_TECLA_CENTER;
	return JOY_TECLA_NINGUNA; 
}

static void Enviar_Evento_Joystick(Joystick_Tecla_t tecla, Joystick_Pulsacion_t tipo){
	MSGQUEUE_JOY_t msg;
	
	if(mid_MsgQueue_Joystick == NULL || tecla == JOY_TECLA_NINGUNA){
		return;
	}
	
	msg.tecla = tecla;
	msg.tipo = tipo;
	osMessageQueuePut(mid_MsgQueue_Joystick, &msg, 0, 0);
}

/* ======================== HILO THJOY ======================== */
void Thread_Joystick(void *argument){
	(void)argument;
	
	uint32_t flag;
	uint32_t tick_freq = osKernelGetTickFreq();
	uint32_t rebote_ticks = tick_freq/20U;
	uint32_t umbral_larga_ticks = tick_freq;
	
	Joystick_Tecla_t tecla_actual = JOY_TECLA_NINGUNA;
	uint32_t tick_inicio=0U;
	
	if(rebote_ticks == 0U)
		rebote_ticks=1U;
	
	while(1){
		flag = osThreadFlagsWait(FLAG_JOYSTICK | FLAG_TIMER, osFlagsWaitAny, osWaitForever);
		if(flag & osFlagsError)
			osThreadExit();
		
		if(flag & FLAG_JOYSTICK)
			(void)osTimerStart(timer_id, rebote_ticks);
		
		if(flag & FLAG_TIMER){
			Joystick_Tecla_t leida = Leer_Tecla_Activa();
			uint32_t ahora = osKernelGetTickCount();
			
			if(leida != JOY_TECLA_NINGUNA && tecla_actual == JOY_TECLA_NINGUNA){
				tecla_actual = leida;
				tick_inicio = ahora;
			}
			else if(leida == JOY_TECLA_NINGUNA && tecla_actual != JOY_TECLA_NINGUNA){
				uint32_t duracion = ahora-tick_inicio;
				Joystick_Pulsacion_t tipo = (duracion >= umbral_larga_ticks) ? JOY_PULSACION_LARGA : JOY_PULSACION_CORTA;
				
				Enviar_Evento_Joystick(tecla_actual, tipo);
				tecla_actual = JOY_TECLA_NINGUNA;
			}
		}
	}//while
} // void Thread_Joystick(void *argument){




/* =================== CALLBACK TIMER ==================== */

void Timer_Callback(void *argument){
	(void)argument;
	osThreadFlagsSet(tid_Thjoy, FLAG_TIMER);
}

/* =================== CALLBACK EXTI ==================== */

void EXTI15_10_IRQHandler(void){

    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_10);
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_11);
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_12);
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_14);
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_15);
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){
	if(GPIO_Pin == GPIO_PIN_10 ||
		 GPIO_Pin == GPIO_PIN_11 ||
		 GPIO_Pin == GPIO_PIN_12 ||
		 GPIO_Pin == GPIO_PIN_14 ||
		 GPIO_Pin == GPIO_PIN_15){
			osThreadFlagsSet(tid_Thjoy, FLAG_JOYSTICK);
		 }
}