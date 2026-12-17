#include "stm32f10x.h"                  // Device header
#include "misc.h"	//AI指正错误后调整：NVIC配置需要misc库
#include "ETR.h"

volatile uint32_t ETR_Freq = 0;	//AI指正错误后调整（新增）：ETR实测频率(Hz)，由TIM3门控中断每0.5s刷新一次

void ETR_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
	TIM_TimeBaseInitTypeDef TIM_TimBaseStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1,ENABLE);

	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
	GPIO_InitStructure.GPIO_Pin = 12;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);	//AI指正错误后调整：原来只填了结构体却漏掉了GPIO_Init调用，PA12从未被初始化

	TIM_TimBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
	TIM_TimBaseStructure.TIM_CounterMode =TIM_CounterMode_Up;
	TIM_TimBaseStructure.TIM_Period = 0xFFFF;
	TIM_TimBaseStructure.TIM_Prescaler = 0;

	TIM_TimeBaseInit(TIM1,&TIM_TimBaseStructure);

	TIM_ETRClockMode2Config(TIM1,TIM_ExtTRGPSC_OFF,TIM_ExtTRGPolarity_NonInverted,0);

	TIM_SetCounter(TIM1,0);
	TIM_Cmd(TIM1,ENABLE);
}

/**
  * 函    数：启动ETR测频门控
  * 参    数：无
  * 返 回 值：无
  * 注意事项：AI指正错误后调整（新增）。ETR时钟模式2只让TIM1对外部脉冲计数，
  *           测频率必须配一个固定时间窗。这里用TIM3做0.5s门控：
  *           TIM3溢出中断里读TIM1计数值并清零，频率=计数值×2
  */
void ETR_MeasureStart(void)
{
	TIM3->SMCR &= (uint16_t)~TIM_SMCR_SMS;	//AI指正错误后调整：F1标准库没有SlaveMode_Disable宏，直接清SMS位关闭从模式，TIM3暂时当普通时基用
	TIM_PrescalerConfig(TIM3, 549, TIM_PSCReloadMode_Immediate);	//72M/550≈131kHz计数，65536个计数≈0.5s
	TIM_SetCounter(TIM3, 0);
	TIM_ClearFlag(TIM3, TIM_FLAG_Update);
	TIM_ITConfig(TIM3, TIM_IT_Update, ENABLE);

	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel = TIM3_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
	NVIC_Init(&NVIC_InitStructure);

	TIM_Cmd(TIM3, ENABLE);
}

/**
  * 函    数：停止ETR测频门控
  * 参    数：无
  * 返 回 值：无
  * 注意事项：AI指正错误后调整（新增）。切回IC模式前调用，关闭TIM3更新中断
  */
void ETR_MeasureStop(void)
{
	TIM_ITConfig(TIM3, TIM_IT_Update, DISABLE);

	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel = TIM3_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelCmd = DISABLE;
	NVIC_Init(&NVIC_InitStructure);
}

/**
  * 函    数：TIM3中断服务函数
  * 参    数：无
  * 返 回 值：无
  * 注意事项：AI指正错误后调整（新增）。ETR模式下TIM3改当测频门控，
  *           每次溢出(约0.5s)读一次TIM1的计数。100kHz时约5万计数，16位不溢出
  */
void TIM3_IRQHandler(void)
{
	if(TIM_GetITStatus(TIM3, TIM_IT_Update) == SET)
	{
		ETR_Freq = (uint32_t)TIM_GetCounter(TIM1) * 2;	//0.5s门控，×2就是Hz
		TIM_SetCounter(TIM1, 0);
		TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
	}
}
