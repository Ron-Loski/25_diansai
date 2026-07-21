#ifndef __COMMAND_H_
#define __COMMAND_H_

#include "stm32h7xx_hal.h"
#include <string.h>
#include "usart.h"
#include "arm_math.h"
#include "My_Math.h"
#include "filter_emulation.h"

extern uint32_t FPGA_Freq;
extern float32_t AMP_Step;
extern float32_t AMP_Step1;
extern float32_t AMP_Volatge;
extern uint16_t FPGA_AMP ;
extern float32_t Base4_VoltageStep;
extern volatile uint8_t FilterType;

void Command_Judege(char *Line);
void Command_Execute(void);
void Command_Base_3(void);
void Command_Base_4(void);
void Command_Study(void);

#endif
