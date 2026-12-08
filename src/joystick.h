#ifndef __JOYSTICK_H
#define __JOYSTICK_H

#include <stdint.h>
#include "cmsis_os2.h"

typedef enum{
	JOY_TECLA_NINGUNA=0, 
	JOY_TECLA_UP, 
	JOY_TECLA_DOWN, 
	JOY_TECLA_LEFT, 
	JOY_TECLA_RIGHT, 
	JOY_TECLA_CENTER
}Joystick_Tecla_t;

typedef enum{
	JOY_PULSACION_CORTA=0, 
	JOY_PULSACION_LARGA
}Joystick_Pulsacion_t;


typedef struct{
		Joystick_Tecla_t tecla;
		Joystick_Pulsacion_t tipo; 
}MSGQUEUE_JOY_t;

extern osMessageQueueId_t mid_MsgQueue_Joystick;

	
	int Init_Thjoy (void); 
	
#endif