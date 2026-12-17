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
uint16_t now_size=0;
void freq_adjust(uint32_t ideal_freq)	//AI指正错误后调整：参数改uint32_t，100kHz超出uint16的65535上限
{
	uint16_t adjust_psc=0;
	if(ideal_freq < 100 || ideal_freq > 100000)	//AI指正错误后调整：限制在任务要求的100Hz~100kHz，防止PSC算出负数溢出成65535
		return;
	adjust_psc=(72000000/(720*ideal_freq))-1;
	TIM_PrescalerConfig(TIM2,adjust_psc,TIM_PSCReloadMode_Update);
}
void duty_adjust(uint16_t ideal_duty)
{
	uint16_t adjust_duty=0;
	if(ideal_duty < 10 || ideal_duty > 90)	
		return;
	adjust_duty=720*ideal_duty/100;
	TIM_SetCompare1(TIM2,adjust_duty);
}
int main(void)
{

	OLED_Init();
	Serial_Init();
	PWM_Init();
	IC_Init();
	ETR_Init();		
	MyDMA_Init(100);
	AD_Init();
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
	uint16_t Measure_Mode=0;	
	uint16_t SPEED_Mode=0;
	uint8_t KEYSTATE=0;
	freq_adjust(yourfreq);
	duty_adjust(yourduty);
  while (1)
  {
	  KEYSTATE = Key_Event;	//AI指正错误后调整：改用EXTI中断锁存的按键事件——高速采样时主循环一轮约0.9秒，轮询会错过短按
	  Key_Event = 0;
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
	if(KEYSTATE == 1){           //A5引脚的按键被按了
		Measure_Mode = !Measure_Mode; //电平反转，实现ETR/IC切换
		if(Measure_Mode == 0)//IC模式
		{
			TIM_Cmd(TIM1,DISABLE);
			ETR_MeasureStop();	//AI指正错误后调整：停止0.5s测频门控中断
			TIM_ITConfig(TIM3,TIM_IT_Update | TIM_IT_CC1,DISABLE);
			TIM_SelectSlaveMode(TIM3, TIM_SlaveMode_Reset);	//AI指正错误后调整：恢复输入捕获的从模式复位(测周法)
			TIM_PrescalerConfig(TIM3, 71, TIM_PSCReloadMode_Immediate);	//AI指正错误后调整：恢复1MHz捕获计数
			TIM_SetCounter(TIM3, 0);
			TIM_ClearFlag(TIM3,TIM_FLAG_Update|TIM_FLAG_CC1|TIM_FLAG_CC2);
			TIM_Cmd(TIM3,ENABLE);
		}else if(Measure_Mode == 1) //ETR模式
                {
					TIM_Cmd(TIM3,DISABLE);
			        TIM_ITConfig(TIM3,TIM_IT_Update | TIM_IT_CC1,DISABLE);
			        TIM_ClearFlag(TIM1,TIM_FLAG_Update);
					ETR_Freq = 0;
					ETR_MeasureStart();	//AI指正错误后调整：启动TIM3 0.5s门控，中断里读TIM1计数值得到频率
					TIM_SetCounter(TIM1, 0);
			        TIM_Cmd(TIM1,ENABLE);
				}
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
		    /*采样模式切换*/
			if(KEYSTATE == 2)//PA8被按下
			{
				SPEED_Mode = !SPEED_Mode;
				TIM_Cmd(TIM4,DISABLE);
				if(SPEED_Mode == 1)//低速采样
				{
					now_size=100;	//AI指正错误后调整：原来50个点只有半个周期，显示出来是碎片拼块；100点@10kHz=10ms，正好是100Hz信号的一个完整周期，方波形状才完整
				TIM_Cmd(TIM4,ENABLE);
					TIM_PrescalerConfig(TIM4,3599,TIM_PSCReloadMode_Update);	
					MyDMA_Transfer();
				}else if(SPEED_Mode == 0)//高速采样
				{
					now_size=2000;
				TIM_Cmd(TIM4,ENABLE);
					TIM_PrescalerConfig(TIM4,41,TIM_PSCReloadMode_Update);
					MyDMA_Transfer();
				}
				TIM_Cmd(TIM4,ENABLE);
			}
/*输出PWM波形到VOFA+*/
            {
            char vofa_buf[32];
            uint16_t i;
            if(now_size == 0) now_size = 100; // 防止未按键切换模式时 now_size 为 0 不发数据
            for(i = 0; i < now_size; i++)
        {
            sprintf(vofa_buf, "%u,%u,%u\n", ADC_ALTER[i], yourfreq, yourduty);
            Serial_SendString(vofa_buf);// FireWater协议：逗号分隔通道，\n结尾。通道0: ADC采集波形 通道1: 频率(Hz) 通道2: 占空比(%)
            
        }
    }
		    /*OLED显示*/
			OLED_ShowString(1, 6, "           ");
			OLED_ShowNum(1, 6, yourfreq,6);	
			OLED_ShowString(2, 6, "           ");
			OLED_ShowNum(2, 6, yourduty,2);
			OLED_ShowChar(2,8,'%');
	        OLED_ShowNum(3,11,Measure_Mode,1);
	        OLED_ShowNum(4,11,SPEED_Mode,1);
  }
}
