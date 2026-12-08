#ifndef __LCD_H
#define __LCD_H

#include <stdint.h>
#include "cmsis_os2.h"

#define LCD_TEXT_MAX_LEN 40U

typedef struct{
	uint8_t linea;
	uint8_t texto[LCD_TEXT_MAX_LEN];
}MSGQUEUE_LCD_t;

extern osMessageQueueId_t mid_MsgQueue_LCD;

int Init_Thread_LCD(void);

#endif