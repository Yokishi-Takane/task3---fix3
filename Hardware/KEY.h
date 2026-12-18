#ifndef __KEY_H
#define __KEY_H

void Key_Init(void);
uint8_t Key_GetNum(void);
uint8_t Key_Poll(void);
uint8_t Key_Scan(void);	//AI指正错误后调整：新增非阻塞按键扫描，主循环每轮调用
extern volatile uint8_t Key_Event;	//AI指正错误后调整：EXTI中断锁存的按键事件(1=A5, 2=PA8)
#endif
