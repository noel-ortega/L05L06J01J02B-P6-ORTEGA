#include "clock.h"
#include "cmsis_os2.h"

volatile uint8_t reloj_horas = 0;
volatile uint8_t reloj_minutos = 0;
volatile uint8_t reloj_segundos = 0;
volatile uint32_t contador_seg = 0;

static osThreadId_t reloj_thread_id = NULL;

static void Reloj_Sincronizar_Desde_Seg(uint32_t	total_seg)
{
	uint32_t h = (total_seg/3600)%100;
	uint32_t m = (total_seg%3600)/60;
	uint32_t s = total_seg % 60;
	
	reloj_horas = h;
	reloj_minutos = m;
	reloj_segundos = s;
}

static void Reloj_Thread(void *argument){
	(void)argument;
	
	while(1){
		osDelay(1000);
		contador_seg++;
		Reloj_Sincronizar_Desde_Seg(contador_seg);
	}
}


int Init_Clock(void)
{
    const osThreadAttr_t attr_reloj = {
        .name = "Reloj_Thread",
        .stack_size = 512U
    };

    contador_seg   = 0;
    reloj_horas    = 0;
    reloj_minutos  = 0;
    reloj_segundos = 0;

    reloj_thread_id = osThreadNew(Reloj_Thread, NULL, &attr_reloj);
    if (reloj_thread_id == NULL)
    {
        return -1;
    }

    return 0;
}

void Reloj_Set_Tiempo(uint8_t horas, uint8_t minutos, uint8_t segundos){
	if(horas>99) horas = 99;
	if(minutos>59) minutos=59;
	if(segundos>59) segundos=59;
	
	contador_seg = ((uint32_t)horas*3600)+((uint32_t)minutos*60)+((uint32_t)segundos);
	Reloj_Sincronizar_Desde_Seg(contador_seg);
}

void Reloj_Reset(void){
	Reloj_Set_Tiempo(0,0,0);
}

