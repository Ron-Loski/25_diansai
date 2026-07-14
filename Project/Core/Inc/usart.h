/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.h
  * @brief   This file contains all the function prototypes for
  *          the usart.c file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __USART_H__
#define __USART_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#include "Command.h"

#define CMD_LINE_SIZE 64

extern char cmd_line[CMD_LINE_SIZE];
extern uint16_t cmd_index;
/* USER CODE END Includes */

extern UART_HandleTypeDef huart1;

extern UART_HandleTypeDef huart2;

/* USER CODE BEGIN Private defines */
void UART_HandleLine(char *Line);
void UART_ParaData(uint8_t *Data, uint16_t len);
/* USER CODE END Private defines */

void MX_USART1_UART_Init(void);
void MX_USART2_UART_Init(void);

/* USER CODE BEGIN Prototypes */
void USART_Send(uint8_t *Buff, uint32_t Size);
void FPGA_Send_FreqWord(uint32_t word);
void FPGA_Send_FreqHz(uint32_t hz);
void FPGA_Set_AmpPermille(uint16_t permille);

typedef enum {
	FPGA_WAVE_SINE = 0,
	FPGA_WAVE_TRIANGLE,
	FPGA_WAVE_RECTANGLE
} FPGA_Waveform_t;

void FPGA_Set_Waveform(FPGA_Waveform_t waveform);
void FPGA_Set_DutyPercent(uint8_t percent);

extern FPGA_Waveform_t FPGA_Waveform;
extern uint8_t FPGA_DutyPercent;

#define hz(x)  FPGA_Send_FreqHz((uint32_t)((float)(x) + 0.5f))                                  
#define khz(x) FPGA_Send_FreqHz((uint32_t)((float)(x) * 1000.0f + 0.5f))                        
#define mhz(x) FPGA_Send_FreqHz((uint32_t)((float)(x) * 1000000.0f + 0.5f))
	
typedef enum {
	Freq5Plus = 1,
	Freq5Minus,
	Freq10Plus,
	Freq10Minus,
	Freq100Plus,
	Freq100Minus,
	Freq200Plus,
	Freq200Minus,
	Freq1000Plus,
	Freq1000Minus,
	Freq50000Plus,
	Freq50000Minus,
	AmpPlus,
	AmpMinus,
	AmpPlus1,
	AmpMinus1,
	Base3,
	Base4_StepPlus,
	Base4_StepMinus,
	Study_Button,
	WaveSine,
	WaveTriangle,
	WaveRectangle,
	DutyPlus,
	DutyMinus
}Commandtypdef;

extern volatile Commandtypdef Command;

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __USART_H__ */

