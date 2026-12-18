#include "stm32f10x.h"                  // Device header
#include "Delay.h"
#include "misc.h"	//AI指正错误后调整：EXTI中断需要misc库的NVIC配置

volatile uint8_t Key_Event = 0;	//AI指正错误后调整（新增）：按键事件，1=A5按下，2=PA8按下，主循环读取后清零

void Key_Init(void){
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_4 | GPIO_Pin_5;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);
}

/**
  * 函    数：EXTI9_5中断服务函数（A5/PA8按键）
  * 参    数：无
  * 返 回 值：无
  * 注意事项：AI指正错误后调整（新增）。按键按下瞬间触发，锁存到Key_Event
  */
uint8_t Key_GetNum(void){
	uint8_t KeyNum = 0;
	if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0){
		Delay_ms(20);
		while(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0);//确认按键是否处于未松开状态
		Delay_ms(20);//消抖处理
		KeyNum = 1;
	}
	if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_4) == 0){
		Delay_ms(20);
		while(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_4) == 0);
		Delay_ms(20);
		KeyNum = 2;
	}
	return KeyNum;
}
uint8_t Key_Poll(void)
{
    static uint8_t k4_last = 1, k5_last = 1;
    uint8_t k4_now = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4);
    uint8_t k5_now = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5);
    uint8_t ret = 0;

    if (k4_last == 1 && k4_now == 0) {       // PA4 按下下降沿
        Delay_ms(15);
        if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4) == 0) ret = 2;
    }
    if (k5_last == 1 && k5_now == 0) {       // PA5 按下下降沿
        Delay_ms(15);
        if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5) == 0) ret = 1;
    }

    k4_last = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4);
    k5_last = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5);
    return ret;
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
	}else if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_4) == 0){
		num = 2;
	}
	//AI指正错误后调整：消抖改为按"时间"消抖(固定20ms延时确认)，原来按循环轮数计数——
	//高速采样时主循环一轮约0.7秒，要按住按键十几秒才能触发一次，几乎失灵
	if(num != 0 && pressed == 0){	//检测到按下：延时20ms再确认一次电平，消抖
		Delay_ms(20);
		if(num == 1 && GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0){
			pressed = 1;
		}else if(num == 2 && GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_4) == 0){
			pressed = 2;
		}
	}else if(num == 0 && pressed != 0){	//检测到松开：延时20ms确认后返回本次键值
		Delay_ms(20);
		uint8_t still = 0;
		if(pressed == 1 && GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_5) == 0) still = 1;
		if(pressed == 2 && GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_4) == 0) still = 1;
		if(still == 0){
			uint8_t ret = pressed;
			pressed = 0;
			return ret;
		}
	}
	return 0;
}


	
