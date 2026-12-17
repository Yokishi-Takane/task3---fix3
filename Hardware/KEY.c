#include "stm32f10x.h"                  // Device header
#include "Delay.h"
#include "misc.h"	//AI指正错误后调整：EXTI中断需要misc库的NVIC配置

volatile uint8_t Key_Event = 0;	//AI指正错误后调整（新增）：按键事件，1=A5按下，2=PA8按下，主循环读取后清零

void Key_Init(void){
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_5;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);

	//AI指正错误后调整（新增）：按键改为EXTI外部中断检测——高速采样时主循环一轮约0.9秒，
	//轮询扫描会错过短按，中断方式按下即触发，事件锁存到Key_Event等主循环处理
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO,ENABLE);	//EXTI需要AFIO时钟
	GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, GPIO_PinSource5);	//PA5接到EXTI5
	GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, GPIO_PinSource8);	//PA8接到EXTI8

	EXTI_InitTypeDef EXTI_InitStructure;
	EXTI_InitStructure.EXTI_Line = EXTI_Line5 | EXTI_Line8;
	EXTI_InitStructure.EXTI_LineCmd = ENABLE;
	EXTI_InitStructure.EXTI_Mode = EXTI_Mode_Interrupt;
	EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Falling;	//按下为低电平，检测下降沿
	EXTI_Init(&EXTI_InitStructure);

	NVIC_InitTypeDef NVIC_InitStructure;	//EXTI5~EXTI9共用一个中断向量
	NVIC_InitStructure.NVIC_IRQChannel = EXTI9_5_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
	NVIC_Init(&NVIC_InitStructure);
}

/**
  * 函    数：EXTI9_5中断服务函数（A5/PA8按键）
  * 参    数：无
  * 返 回 值：无
  * 注意事项：AI指正错误后调整（新增）。按键按下瞬间触发，锁存到Key_Event
  */
void EXTI9_5_IRQHandler(void)
{
	if(EXTI_GetITStatus(EXTI_Line5) != RESET){
		if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0){	//再读一次电平，简单消抖
			Key_Event = 1;
		}
		EXTI_ClearITPendingBit(EXTI_Line5);
	}
	if(EXTI_GetITStatus(EXTI_Line8) != RESET){
		if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_8) == 0){
			Key_Event = 2;
		}
		EXTI_ClearITPendingBit(EXTI_Line8);
	}
}

uint8_t Key_GetNum(void){
	uint8_t KeyNum = 0;
	if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0){
		Delay_ms(20);
		while(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0);//确认按键是否处于未松开状态
		Delay_ms(20);//消抖处理
		KeyNum = 1;
	}
	if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_8) == 0){
		Delay_ms(20);
		while(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_8) == 0);
		Delay_ms(20);
		KeyNum = 2;
	}
	return KeyNum;
}

/**
  * 函    数：按键扫描（非阻塞）
  * 参    数：无
  * 返 回 值：0=无按键，1=A5按下并松开一次，2=PA8按下并松开一次
  * 注意事项：AI指正错误后调整（新增函数）。原Key_GetNum按住不放会卡死主循环，
  *           导致串口流式发送中断，流式应用必须用非阻塞扫描
  */
uint8_t Key_Scan(void){
	static uint8_t pressed = 0;	//当前按住的键：0=无，1=A5，2=PA8
	uint8_t num = 0;
	if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0){
		num = 1;
	}else if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_8) == 0){
		num = 2;
	}
	//AI指正错误后调整：消抖改为按"时间"消抖(固定20ms延时确认)，原来按循环轮数计数——
	//高速采样时主循环一轮约0.7秒，要按住按键十几秒才能触发一次，几乎失灵
	if(num != 0 && pressed == 0){	//检测到按下：延时20ms再确认一次电平，消抖
		Delay_ms(20);
		if(num == 1 && GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0){
			pressed = 1;
		}else if(num == 2 && GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_8) == 0){
			pressed = 2;
		}
	}else if(num == 0 && pressed != 0){	//检测到松开：延时20ms确认后返回本次键值
		Delay_ms(20);
		uint8_t still = 0;
		if(pressed == 1 && GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0) still = 1;
		if(pressed == 2 && GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_8) == 0) still = 1;
		if(still == 0){
			uint8_t ret = pressed;
			pressed = 0;
			return ret;
		}
	}
	return 0;
}


	
