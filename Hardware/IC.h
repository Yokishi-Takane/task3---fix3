#ifndef __IC_H
#define __IC_H
uint32_t IC_GetFreq(void);
uint16_t IC_GetDuty(void);	//AI指正错误后调整：新增占空比测量
void IC_Init(void);
#endif
