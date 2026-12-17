#include "stm32f10x.h"                  // Device header
void IC_Init(void)
{
	/*开启时钟*/
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);			//开启TIM3的时钟
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);			//开启GPIOA的时钟
	
	/*GPIO重映射*/
//	RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO, ENABLE);			//开启AFIO的时钟，重映射必须先开启AFIO的时钟
//	GPIO_PinRemapConfig(GPIO_PartialRemap1_TIM2, ENABLE);			//将TIM2的引脚部分重映射，具体的映射方案需查看参考手册
//	GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);		//将JTAG引脚失能，作为普通GPIO引脚使用
	
	/*GPIO初始化*/
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;		
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);							//将PA0引脚初始化为复用推挽输出	
																	//受外设控制的引脚，均需要配置为复用模式		
	
	/*配置时钟源*/
	TIM_InternalClockConfig(TIM3);		//选择TIM2为内部时钟，若不调用此函数，TIM默认也为内部时钟
	
	/*时基单元初始化*/
	TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure;				//定义结构体变量
	TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;     //时钟分频，选择不分频，此参数用于配置滤波器时钟，不影响时基单元功能
	TIM_TimeBaseInitStructure.TIM_CounterMode = TIM_CounterMode_Up; //计数器模式，选择向上计数
	TIM_TimeBaseInitStructure.TIM_Period = 65536 - 1;					//计数周期，即ARR的值
	TIM_TimeBaseInitStructure.TIM_Prescaler = 72 - 1;				//预分频器，即PSC的值
	TIM_TimeBaseInitStructure.TIM_RepetitionCounter = 0;            //重复计数器，高级定时器才会用到
	TIM_TimeBaseInit(TIM3, &TIM_TimeBaseInitStructure);             //将结构体变量交给TIM_TimeBaseInit，配置TIM2的时基单元
	
	/*输入捕获初始化*/
	TIM_ICInitTypeDef TIM_ICInitStructure;
	TIM_ICInitStructure.TIM_Channel = TIM_Channel_1;
	TIM_ICInitStructure.TIM_ICFilter = 0x0F;	//AI指正错误后调整：滤波字段只有4位，原来0xFF会覆盖CH2的配置位
	TIM_ICInitStructure.TIM_ICPolarity =  TIM_ICPolarity_Rising;
	TIM_ICInitStructure.TIM_ICPrescaler = TIM_ICPSC_DIV1;
	TIM_ICInitStructure.TIM_ICSelection = TIM_ICSelection_DirectTI;
	TIM_ICInit(TIM3,&TIM_ICInitStructure);
	
	TIM_PWMIConfig(TIM3,&TIM_ICInitStructure);
	 
	 /*主从模式*/
	 TIM_SelectInputTrigger(TIM3,TIM_TS_TI1FP1);
	 TIM_SelectSlaveMode(TIM3,TIM_SlaveMode_Reset);
	 
	 /*开启TIM3*/
	 TIM_Cmd(TIM3,ENABLE);
}
uint32_t IC_GetFreq(void){

	uint16_t period = TIM_GetCapture1(TIM3);
	if(period == 0)	//AI指正错误后调整：还没捕获到信号时防止除零
		return 0;
	return 1000000/period;	//AI指正错误后调整：去掉+1。PSC=71时计数频率正好1MHz，周期计数值的倒数就是频率
}

/**
  * 函    数：获取输入捕获测得的占空比
  * 参    数：无
  * 返 回 值：占空比(%)，0~100
  * 注意事项：AI指正错误后调整（新增函数）。PWM输入模式下CCR1捕获周期宽度、
  *           CCR2捕获高电平宽度，占空比=高电平/周期。任务要求实测占空比并显示
  */
uint16_t IC_GetDuty(void)
{
	uint16_t period = TIM_GetCapture1(TIM3);
	uint16_t high = TIM_GetCapture2(TIM3);
	if(period == 0)	//AI指正错误后调整：防止除零
		return 0;
	return (uint16_t)(100UL * high / period);
}
