#ifndef __ETR_H	//AI指正错误后调整：原来写成__PWM_H，与PWM.h的头文件保护宏冲突
#define __ETR_H

#include "stm32f10x.h"

void ETR_Init(void);
void ETR_MeasureStart(void);	//AI指正错误后调整（新增）：启动0.5s门控测频
void ETR_MeasureStop(void);		//AI指正错误后调整（新增）：停止门控测频
extern volatile uint32_t ETR_Freq;	//AI指正错误后调整（新增）：ETR实测频率(Hz)，由门控中断刷新

#endif
