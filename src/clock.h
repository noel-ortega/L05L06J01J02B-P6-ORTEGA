#ifndef __CLOCK_H
#define __CLOCK_H

#include <stdint.h>

extern volatile uint8_t reloj_horas;
extern volatile uint8_t reloj_minutos;
extern volatile uint8_t reloj_segundos;
extern volatile uint32_t contador_seg;

int Init_Clock(void);
void Reloj_Set_Tiempo(uint8_t horas, uint8_t minutos, uint8_t segundos);
void Reloj_Reset(void);

#endif