#include "stm32f10x.h"                  // Device header
#include "misc.h"	//AI指正错误后调整：NVIC配置需要misc库
#include "ETR.h"

volatile uint32_t ETR_Freq = 0;	//AI指正错误后调整（新增）：ETR实测频率(Hz)，由TIM3门控中断每0.5s刷新一次
extern volatile uint16_t Measure_Mode;
void ETR_Init(void)
{
    // 1. 开时钟
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);
    
    // 2. 禁用JTAG、保留SWD，释放PA15
    GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);
    
    // 3. TIM2部分重映射1：TIM2_CH1_ETR -> PA15
    GPIO_PinRemapConfig(GPIO_PartialRemap1_TIM2, ENABLE);
    
    // 4. PA15浮空或上拉输入
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_15;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING; // 或 GPIO_Mode_IPU
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    
    // 5. TIM2时基：ETR模式下外部脉冲直接计数，PSC设0，ARR设最大
    TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure;
    TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInitStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInitStructure.TIM_Period = 65535;
    TIM_TimeBaseInitStructure.TIM_Prescaler = 0;
    TIM_TimeBaseInitStructure.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseInitStructure);

    // 6. ETR外部时钟模式2
    TIM_ETRClockMode2Config(
    TIM2,
    TIM_ExtTRGPSC_OFF,
    TIM_ExtTRGPolarity_NonInverted,
    0x03);

    // 7. 清零并启动
    TIM_ClearFlag(TIM2, TIM_FLAG_Update);
    TIM_SetCounter(TIM2, 0);
    TIM_Cmd(TIM2, ENABLE);
}
void ETR_MeasureStart(void)
{
    /* 1. TIM2：ETR 计数，清零并启动；不要改 PSC=0 / ARR=65535 的初始化配置 */
    TIM_Cmd(TIM2, DISABLE);
    TIM_SetCounter(TIM2, 0);
    TIM_ClearFlag(TIM2, TIM_FLAG_Update);
    TIM_Cmd(TIM2, ENABLE);

    /* 2. TIM3：作为 0.5s 内部时钟门控定时器 */
    TIM_Cmd(TIM3, DISABLE);

    TIM3->SMCR = 0;                      // 退出从模式、清触发源（IC模式的 TI1FP1 复位不能留）
    TIM_SetAutoreload(TIM3, 65535);      // ARR=65535
    TIM_PrescalerConfig(TIM3, 549, TIM_PSCReloadMode_Immediate); // 72MHz/550 ≈ 131kHz
    TIM_SetCounter(TIM3, 0);

    /* 3. 关掉 IC 用的 CC1 中断，清所有残留标志，再开 Update 中断 */
    TIM_ITConfig(TIM3, TIM_IT_CC1, DISABLE);
    TIM_ITConfig(TIM3, TIM_IT_Update, DISABLE);
    TIM_ClearFlag(TIM3, TIM_FLAG_Update | TIM_FLAG_CC1 | TIM_FLAG_CC2);
    TIM_ITConfig(TIM3, TIM_IT_Update, ENABLE);

    /* 4. 使能 TIM3 中断向量 */
    NVIC_InitTypeDef NVIC_InitStructure;
    NVIC_InitStructure.NVIC_IRQChannel = TIM3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_Init(&NVIC_InitStructure);

    /* 5. 启动门控 */
    TIM_Cmd(TIM3, ENABLE);
}

void ETR_MeasureStop(void)
{
    TIM_ITConfig(TIM3, TIM_IT_Update, DISABLE);
    TIM_Cmd(TIM3, DISABLE);
}
void TIM3_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM3, TIM_IT_Update) == SET)
    {
        if (Measure_Mode == 1)
        {
            ETR_Freq = (uint32_t)TIM_GetCounter(TIM2) * 2; // 0.5s门控
            TIM_SetCounter(TIM2, 0);
        }
        TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    }
}