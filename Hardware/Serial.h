#ifndef __SERIAL_H
#define __SERIAL_H
#include "stm32f10x.h"

void Serial_Init(void);
void Serial_SendByte(uint8_t Byte);
void Serial_SendString(char *String);
void Serial_SendNumber(uint32_t Number, uint8_t Length);	//AI指正错误后调整：与Serial.c的定义对齐，原来少了Length参数

extern char Serial_RxPacket[100];	//AI指正错误后调整：与Serial.c的定义对齐，原来写的32
extern uint8_t Serial_RxFlag;		//接收标志：1=收到一行新指令，处理完后需置0
extern volatile uint16_t Serial_RxCount;	//收到的字节总数（诊断用）

#endif
