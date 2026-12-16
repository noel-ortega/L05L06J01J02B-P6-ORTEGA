 /* ** Fichero mod_LCD .c ** */

 // Creelo , se añadira aquí todo el código que maneja el LCD

 // Debe contener dos threads , uno de gestión y otro de test
 // Tambi én se irán añadiendo las funciones de inicialización del LCD
// Thread de gestion

#include "cmsis_os2.h"                          // CMSIS RTOS header file
#include "stm32f4xx_hal.h"
#include <stdlib.h> 
#include "Driver_SPI.h"
#include "mod_LCD.h"
#include "Arial12x12.h"
#include "string.h"
#include "stdio.h"

extern ARM_DRIVER_SPI Driver_SPI1;
static ARM_DRIVER_SPI *SPIdrv = &Driver_SPI1;

static osThreadId_t tid_th_LCD;
static osThreadId_t tid_th_LCD_test;

static void th_LCD_test(void *);
static void th_LCD(void *);

 typedef struct{
 uint8_t Buf [40];
 uint8_t linea ;
} MSGQUEUE_LCD_t ;

osMessageQueueId_t mid_MsgQueue_LCD;


int Init_th_LCD(void){
	tid_th_LCD = osThreadNew(th_LCD, NULL, NULL);
	if(tid_th_LCD==NULL){
		return -1;
	}
	return 0;
}

int Init_th_LCD_test(void){
	tid_th_LCD_test = osThreadNew(th_LCD_test, NULL, NULL);
	if(tid_th_LCD_test==NULL){
		return -1;
	}
	return 0;
}

unsigned char buffer[512] = {0};


void LCD_reset(void);
void LCD_init(void);
void LCD_wr_data(unsigned char data);
void LCD_wr_cmd(unsigned char cmd);
void LCD_init(void);
void LCD_update(void);
void LCD_symbolToLocalBuffer_L1( uint8_t symbol );
void LCD_symbolToLocalBuffer_L1_pos( uint8_t symbol, uint8_t pos );
void Escribe_L1(uint8_t *cadena);
void LCD_symbolToLocalBuffer_L2_pos ( uint8_t symbol, uint8_t pos );
void Escribe_L2(uint8_t *cadena);


void cb_spi(uint32_t event){
	if(event & ARM_SPI_EVENT_TRANSFER_COMPLETE){
		osThreadFlagsSet(tid_th_LCD, 0x0001);
	}
	if(event & (ARM_SPI_EVENT_DATA_LOST | ARM_SPI_EVENT_MODE_FAULT)){
		osThreadFlagsSet(tid_th_LCD, 0x0002);
	}
}

void th_LCD(void *argument){
	(void)argument;
	LCD_reset();
	LCD_init();
	MSGQUEUE_LCD_t msg;
	
	mid_MsgQueue_LCD = osMessageQueueNew(4, sizeof(MSGQUEUE_LCD_t), NULL);
	
	while(1){
		if(osMessageQueueGet(mid_MsgQueue_LCD, &msg, NULL, osWaitForever)==osOK){
			if(msg.linea==1){
				Escribe_L1(msg.Buf);
			}else if(msg.linea==2){
				Escribe_L2(msg.Buf);
			}
			LCD_update();
		}
	}
}


void th_LCD_test(void *argument){
	(void)argument;
	
	MSGQUEUE_LCD_t msg1;
	MSGQUEUE_LCD_t msg2;
	int valor1= 1234;
	float valor2 = 3.14159;
	
	osDelay(50);
	sprintf((char *)msg1.Buf, "Prueba valorD 1: %u", valor1);
	msg1.linea=1;
	osMessageQueuePut(mid_MsgQueue_LCD, &msg1, 0,0);
	sprintf((char *)msg2.Buf, "Prueba valorF 2: %.5f", valor2);
	msg2.linea=2;
	osMessageQueuePut(mid_MsgQueue_LCD, &msg2, 0,0);
	while(1){
		osDelay(1000);

		
		LCD_update();
	}
}





void LCD_reset(void){
	//Configuracion Bus SPI
	SPIdrv->Initialize(cb_spi);
	SPIdrv->PowerControl(ARM_POWER_FULL);
	SPIdrv->Control(ARM_SPI_MODE_MASTER|
									ARM_SPI_CPOL1_CPHA1 |
									ARM_SPI_MSB_LSB	|
									ARM_SPI_DATA_BITS(8), 20000000); //20MHz

		GPIO_InitTypeDef GPIO_InitStruct={0};

		__HAL_RCC_GPIOA_CLK_ENABLE();
		__HAL_RCC_GPIOD_CLK_ENABLE();
		__HAL_RCC_GPIOF_CLK_ENABLE();

	//Configuracion Pines A0, CS y Reset
		GPIO_InitStruct.Pin=GPIO_PIN_6;
		GPIO_InitStruct.Mode=GPIO_MODE_OUTPUT_PP;
		GPIO_InitStruct.Pull=GPIO_NOPULL;
		GPIO_InitStruct.Speed=GPIO_SPEED_HIGH;
		HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

		GPIO_InitStruct.Pin=GPIO_PIN_14;
		HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

		GPIO_InitStruct.Pin=GPIO_PIN_13;
		HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

//Initiamos los pines a 1		
		HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_SET); //CS=1
		HAL_GPIO_WritePin(GPIOF, GPIO_PIN_13, GPIO_PIN_SET);//A0=1
		HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);//RESET=1
		
		//generamos un pulso de reset
		HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
		osDelay(1);
		HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
		osDelay(1);
}

void LCD_wr_data(unsigned char data){
	HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_RESET); //CS=0;
	HAL_GPIO_WritePin(GPIOF, GPIO_PIN_13, GPIO_PIN_SET);	//A0=1 
	SPIdrv->Send(&data, sizeof(data));
	
	osThreadFlagsWait(0x0001|0x0002, osFlagsWaitAny, osWaitForever);
	
	HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_SET);
	
}

void LCD_wr_cmd(unsigned char cmd){
		HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_RESET); //CS=0;
	HAL_GPIO_WritePin(GPIOF, GPIO_PIN_13, GPIO_PIN_RESET);	//A0=0
	SPIdrv->Send(&cmd, sizeof(cmd));
	
	osThreadFlagsWait(0x0001|0x0002, osFlagsWaitAny, osWaitForever);
	
	HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_SET);
}


void LCD_init(){
		LCD_wr_cmd(0xAE); //Display off
		LCD_wr_cmd(0xA2); //Tension de polarizacion del LCD a 1/9
		LCD_wr_cmd(0xA0); //Direccionamiento de RAM de datos normal
		LCD_wr_cmd(0xC8); //Scan
		LCD_wr_cmd(0x22); //Resistencias
		LCD_wr_cmd(0x2F); //Power ON
		LCD_wr_cmd(0x40); //Linea donde empieza el display
		LCD_wr_cmd(0xAF); //DISPLAY ON
		LCD_wr_cmd(0x81);	//Contraste
		LCD_wr_cmd(0x20); //Valor de contraste
		LCD_wr_cmd(0xA4); //Display all points normal
		LCD_wr_cmd(0xA6); //LCD display normal
}


void LCD_update(void){
	int i ;
 LCD_wr_cmd (0x00 ) ; // 4 bits de la parte baja de la direcci ón a 0
 LCD_wr_cmd (0x10 ) ; // 4 bits de la parte alta de la direcci ón a 0
 LCD_wr_cmd (0xB0 ) ; // Pá gina 0
 for ( i =0; i <128; i ++) {
 LCD_wr_data ( buffer [ i ]) ;
 }
 LCD_wr_cmd (0x00 ) ; // 4 bits de la parte baja de la direcci ón a 0
 LCD_wr_cmd (0x10 ) ; // 4 bits de la parte alta de la direcci ón a 0
 LCD_wr_cmd (0xB1 ) ; // Pá gina 1
 for ( i =128; i <256; i ++) {
 LCD_wr_data ( buffer [ i ]) ;
 }
 LCD_wr_cmd (0x00 ) ;
 LCD_wr_cmd (0x10 ) ;
 LCD_wr_cmd (0xB2 ) ; //Pá gina 2
 for ( i =256; i <384; i ++) {
 LCD_wr_data ( buffer [ i ]) ;
 }
 LCD_wr_cmd (0x00 ) ;
 LCD_wr_cmd (0x10 ) ;
 LCD_wr_cmd (0xB3 ) ; // Pagina 3
 for ( i =384; i <512; i ++) {
 LCD_wr_data ( buffer [ i ]) ;
}
}



void LCD_symbolToLocalBuffer_L1_pos ( uint8_t symbol, uint8_t pos ) {

static uint16_t positionL1 =0;
uint8_t i , value1 , value2 ;
uint16_t offset =0;
	if(pos){
		positionL1=0;
	}
offset =25*( symbol - ' ') ;
for ( i =0; i <12; i ++) {

 value1 = Arial12x12[ offset + i *2+1];
 value2 = Arial12x12[ offset + i *2+2];

 buffer [ i + positionL1 ]= value1 ;
 buffer [ i +128+ positionL1 ]= value2 ;
 }
  positionL1 = positionL1 + Arial12x12[ offset ];
}


void LCD_symbolToLocalBuffer_L2_pos ( uint8_t symbol, uint8_t pos ) {
static uint16_t positionL1 =0;
uint8_t i , value1 , value2 ;
uint16_t offset =0;
	if(pos){
		positionL1=0;
	}
offset =25*( symbol - ' ') ;
for ( i =0; i <12; i ++) {

 value1 = Arial12x12[ offset + i *2+1];
 value2 = Arial12x12[ offset + i *2+2];

 buffer [256+ i + positionL1 ]= value1 ;
 buffer [256+ i +128 + positionL1 ]= value2 ;
 }
  positionL1 = positionL1 + Arial12x12[ offset ];
}


void LCD_symbolToLocalBuffer_L1(uint8_t symbol){
	LCD_symbolToLocalBuffer_L1_pos(symbol, 0);
}



void Escribe_L1(uint8_t *cadena){
	uint8_t primero = 1;
	uint8_t idx = 0;
		for(int i=0; i<255; i++){
		buffer[i]=0x00;
	}
	while(cadena[idx] != '\0'){
		LCD_symbolToLocalBuffer_L1_pos(cadena[idx], primero);
		primero=0;
		idx++;
	}
}


void Escribe_L2(uint8_t *cadena){
	uint8_t primero = 1;
	uint8_t idx = 0;
	
	for(int i=256; i<512; i++){
		buffer[i]=0x00;
	}
		while(cadena[idx] != '\0'){
		LCD_symbolToLocalBuffer_L2_pos(cadena[idx], primero);
		primero=0;
		idx++;
	}
}






