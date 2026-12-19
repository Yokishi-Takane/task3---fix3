#include "stm32f10x.h"                  // Device header
#include "OLED.h"
#include "PWM.h"
#include "Serial.h"
#include <stdio.h>
#include <string.h>
#include "ADC.h"
#include "MYDMA.h"
#include "IC.h"
#include "KEY.h"
#include "ETR.h"						
uint16_t ADC_ALTER[2000];
uint16_t now_size=100;
void freq_adjust(uint32_t ideal_freq)	//AI指正错误后调整：参数改uint32_t，100kHz超出uint16的65535上限
{
	uint16_t adjust_psc=0;
	if(ideal_freq < 100 || ideal_freq > 100000)	//AI指正错误后调整：限制在任务要求的100Hz~100kHz，防止PSC算出负数溢出成65535
		return;
	adjust_psc=(72000000/(720*ideal_freq))-1;
	TIM_PrescalerConfig(TIM1,adjust_psc,TIM_PSCReloadMode_Update);
}
void duty_adjust(uint16_t ideal_duty)
{
	uint16_t adjust_duty=0;
	if(ideal_duty < 10 || ideal_duty > 90)	
		return;
	adjust_duty=720*ideal_duty/100;
	TIM_SetCompare1(TIM1,adjust_duty);
}
volatile uint16_t Measure_Mode = 0;	
int main(void)
{

	OLED_Init();
	Serial_Init();
	PWM_Init();
	IC_Init();
	ETR_Init();		
	AD_Init();
	TIM_PrescalerConfig(TIM4, 3599, TIM_PSCReloadMode_Update);
    MyDMA_Init(100);
    now_size = 100;
	Key_Init();


	OLED_ShowString(1, 1, "Freq=");
	OLED_ShowString(2, 1, "Duty=");
	OLED_ShowString(3, 1, "CATCHmode=");
	OLED_ShowString(4, 1, "SPEEDmode=");

	uint32_t yourfreq=719;	//AI指正错误后调整：改uint32_t，任务上限100kHz超出uint16范围
	uint16_t State=0;
	uint16_t yourduty=72;
	uint32_t beforef=yourfreq;	
	uint16_t befored=yourduty;
	uint16_t SPEED_Mode=1;
	uint8_t KEYSTATE=0;
	freq_adjust(yourfreq);
	duty_adjust(yourduty);
	uint16_t send_idx = 0;
	uint32_t real_freq = 0;   // 实测频率
    uint16_t real_duty = 0;   // 实测占空比
  while (1)
  {
	  KEYSTATE = 0;
      KEYSTATE = Key_Poll();   // PA4按下返回2，PA5按下返回1，否则0
	/*串口传数据*/
	if(Serial_RxFlag == 1)	
	{
		yourfreq=0;
		yourduty=0;
		State=0;
		uint16_t i=0;
		while(Serial_RxPacket[i] != '\n' && Serial_RxPacket[i] != '\0')
		{
		  if(Serial_RxPacket[i] == 'F' || Serial_RxPacket[i] == 'f')
			  {
				  State=1;
		      }else if(Serial_RxPacket[i] == 'D' || Serial_RxPacket[i] == 'd')
              {
				State=2;
		      }else if(Serial_RxPacket[i] >= '0' && Serial_RxPacket[i] <= '9')
              {
				  if(State == 1)
				  {
					  yourfreq*=10;
					  yourfreq+=Serial_RxPacket[i]-'0';
				  }else if(State == 2)
				  {
					  yourduty*=10;
					  yourduty+=Serial_RxPacket[i]-'0';
				  }
			  }
			  i++;
		 }
		if(yourfreq < 100) yourfreq = beforef;	
		if(yourfreq > 100000) yourfreq = 100000;
		if(yourduty < 10) yourduty = befored;	
		if(yourduty > 90) yourduty = 90;		
		yourduty = (yourduty / 10) * 10;		
		Serial_RxFlag = 0;
	}
	    /*输入捕获模式*/
        if(KEYSTATE == 1){              //A5引脚的按键被按了
            Measure_Mode = !Measure_Mode; //电平反转，实现ETR/IC切换
            if(Measure_Mode == 0) //IC模式
            {
                /* 1. 停掉ETR相关计数和门控中断 */
                TIM_Cmd(TIM2, DISABLE);          // 停掉TIM2的ETR计数
                ETR_MeasureStop();               // 停止TIM3的0.5s门控中断
                TIM_Cmd(TIM3, DISABLE);          // 确保TIM3先停下再改配置
                TIM_ITConfig(TIM3, TIM_IT_Update | TIM_IT_CC1, DISABLE);
            
                /* 2. 清除ETR门控留下的从模式，恢复IC测周的从模式与触发源 */
                TIM3->SMCR &= (uint16_t)~TIM_SMCR_SMS;       // 先清掉SMS从模式位
                TIM_SelectInputTrigger(TIM3, TIM_TS_TI1FP1); // 关键：恢复TI1FP1触发源
                TIM_SelectSlaveMode(TIM3, TIM_SlaveMode_Reset);
            
                /* 3. 恢复TIM3测周时基：1MHz计数(72分频)，满量程ARR */
                TIM_SetAutoreload(TIM3, 65535);
                TIM_PrescalerConfig(TIM3, 71, TIM_PSCReloadMode_Immediate);
                TIM_SetCounter(TIM3, 0);
            
                /* 4. 清标志并启动TIM3 */
                TIM_ClearFlag(TIM3, TIM_FLAG_Update | TIM_FLAG_CC1 | TIM_FLAG_CC2);
                TIM_Cmd(TIM3, ENABLE);
            
                /* IC模式是直接读CCR1/CCR2轮询，不需要开CC1中断和NVIC；
                   原来的NVIC_Init那段可以删掉，或留着但不要开TIM_IT_CC1 */
            }else if(Measure_Mode == 1) //ETR模式
            {
                TIM_Cmd(TIM3, DISABLE);   // 停掉IC模式的TIM3
                TIM_ITConfig(TIM3, TIM_IT_Update | TIM_IT_CC1, DISABLE);
                TIM_ClearFlag(TIM2, TIM_FLAG_Update);   // 原来是TIM1，改成TIM2
                ETR_Freq = 0;
                ETR_MeasureStart();       // 启动TIM2的ETR计数 + TIM3的0.5s门控
                TIM_SetCounter(TIM2, 0);  // 原来是TIM1，改成TIM2
                TIM_Cmd(TIM2, ENABLE);    // 原来是TIM1，改成TIM2
            }
        }
		    /* 根据当前模式读取实测值 */
            if (Measure_Mode == 0) {
            real_freq = IC_GetFreq();
            real_duty = IC_GetDuty()+1;
          } else {
            real_freq = ETR_Freq;
            real_duty = 0;
        }            
			/*改频率与占空比*/
			if(yourfreq != beforef && yourfreq > 0){
			freq_adjust(yourfreq);
			beforef=yourfreq;
			}
			if(yourduty != befored)
			{
				duty_adjust(yourduty);
				befored=yourduty;
			}
            /* 采样模式切换 */
            if(KEYSTATE == 2) // PA4被按下
            {
                SPEED_Mode = !SPEED_Mode;
            
                TIM_Cmd(TIM4, DISABLE);
                DMA_Cmd(DMA1_Channel1, DISABLE);
                DMA_ClearFlag(DMA1_FLAG_TC1 | DMA1_FLAG_HT1 | DMA1_FLAG_TE1);
            
                if(SPEED_Mode == 0) // 低速流式采样：100点 @10kHz
                {
                    now_size = 100;
                    DMA1_Channel1->CCR |= DMA_CCR1_CIRC; // 循环模式
                    DMA_SetCurrDataCounter(DMA1_Channel1, 100);
                    TIM_PrescalerConfig(TIM4, 3599, TIM_PSCReloadMode_Update);
                    DMA_Cmd(DMA1_Channel1, ENABLE);
                    TIM_Cmd(TIM4, ENABLE);
                    send_idx = 0;
                }
                else // SPEED_Mode == 1 高速单帧：2000点
                {
                    now_size = 2000;
                    DMA1_Channel1->CCR &= ~DMA_CCR1_CIRC; // Normal单次
                    DMA_SetCurrDataCounter(DMA1_Channel1, now_size);
                    TIM_PrescalerConfig(TIM4, 41, TIM_PSCReloadMode_Update); // ~857kHz采样
                    ADC_Cmd(ADC1, ENABLE);
            
                    DMA_Cmd(DMA1_Channel1, ENABLE);
                    TIM_Cmd(TIM4, ENABLE);
            
                    // 等2000点采满，加超时
                    uint32_t timeout = 0;
                    while(DMA_GetFlagStatus(DMA1_FLAG_TC1) == RESET)
                    {
                        if(++timeout > 2000000U) break;
                    }
                    DMA_ClearFlag(DMA1_FLAG_TC1);
            
                    // 冻结这一帧
                    TIM_Cmd(TIM4, DISABLE);
                    DMA_Cmd(DMA1_Channel1, DISABLE);
                    send_idx = 0; // 只准备发一次
                }
            }
             /* 输出PWM波形到VOFA+ */
            if(SPEED_Mode == 0)
            {
                /* 100Hz 实时流式模式 */
                char vofa_buf[48];
            
                if(now_size != 100) now_size = 100;
                if(send_idx >= now_size) send_idx = 0;
            
                sprintf(vofa_buf, "%u,%u,%u\n",
                        (unsigned int)ADC_ALTER[send_idx],
                        (unsigned int)real_freq,
                        (unsigned int)real_duty);
                Serial_SendString(vofa_buf);
            
                send_idx++;
            }
            else
            {
                /* 高速单帧发送：每主循环发1点，发完2000点自动停，不卡死 */
                char vofa_buf[32];
            
                if(send_idx < now_size)
                {
                    sprintf(vofa_buf, "%u,%u,%u\n", (unsigned int)ADC_ALTER[send_idx],(unsigned int)real_freq,
                        (unsigned int)real_duty);
                    Serial_SendString(vofa_buf);
                    send_idx++;
                }
            }
		    /*OLED显示*/
			OLED_ShowString(1, 6, "           ");
			OLED_ShowNum(1, 6, real_freq,6);	
			OLED_ShowString(2, 6, "           ");
			OLED_ShowNum(2, 6, real_duty,2);
			OLED_ShowChar(2,8,'%');
	        OLED_ShowNum(3,11,Measure_Mode,1);
	        OLED_ShowNum(4,11,SPEED_Mode,1);
  }
}
