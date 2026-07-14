/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.c
  * @brief   This file provides code for the configuration
  *          of the USART instances.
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
/* Includes ------------------------------------------------------------------*/
#include "usart.h"

/* USER CODE BEGIN 0 */
#include <stdio.h>
#include <string.h>

#define USART1_TX_QUEUE_SIZE 8192U

char cmd_line[CMD_LINE_SIZE];
uint16_t cmd_index = 0;
static uint8_t USART1_RxBuff[USART1_RX_DMA_SIZE];
static uint8_t USART1_TxQueue[USART1_TX_QUEUE_SIZE]
  __attribute__((section("DMA_RAM"), aligned(32)));
static volatile uint8_t USART1_RxRestartPending = 0U;
static uint32_t USART1_RxLastRestartTick = 0U;
static volatile uint16_t USART1_TxHead = 0U;
static volatile uint16_t USART1_TxTail = 0U;
static volatile uint16_t USART1_TxActiveLength = 0U;
static volatile uint8_t USART1_TxBusy = 0U;
USART1_CommandRxStatus_t USART1_CommandRxStatus = {0};
/* USER CODE END 0 */

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart1_rx;
DMA_HandleTypeDef hdma_usart1_tx;

/* USART1 init function */

void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 230400;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart1, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart1, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_EnableFifoMode(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}
/* USART2 init function */

void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 230400;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart2, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart2, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

void HAL_UART_MspInit(UART_HandleTypeDef* uartHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};
  if(uartHandle->Instance==USART1)
  {
  /* USER CODE BEGIN USART1_MspInit 0 */

  /* USER CODE END USART1_MspInit 0 */

  /** Initializes the peripherals clock
  */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USART1;
    PeriphClkInitStruct.Usart16ClockSelection = RCC_USART16CLKSOURCE_D2PCLK2;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
      Error_Handler();
    }

    /* USART1 clock enable */
    __HAL_RCC_USART1_CLK_ENABLE();

    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**USART1 GPIO Configuration
    PB14     ------> USART1_TX
    PA10     ------> USART1_RX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_14;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF4_USART1;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USART1 DMA Init */
    /* USART1_RX Init */
    hdma_usart1_rx.Instance = DMA1_Stream2;
    hdma_usart1_rx.Init.Request = DMA_REQUEST_USART1_RX;
    hdma_usart1_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart1_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart1_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart1_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart1_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart1_rx.Init.Mode = DMA_NORMAL;
    hdma_usart1_rx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart1_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart1_rx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmarx,hdma_usart1_rx);

    /* USART1_TX Init */
    hdma_usart1_tx.Instance = DMA1_Stream4;
    hdma_usart1_tx.Init.Request = DMA_REQUEST_USART1_TX;
    hdma_usart1_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_usart1_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart1_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart1_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart1_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart1_tx.Init.Mode = DMA_NORMAL;
    hdma_usart1_tx.Init.Priority = DMA_PRIORITY_MEDIUM;
    hdma_usart1_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart1_tx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmatx,hdma_usart1_tx);

    /* USART1 interrupt Init */
    HAL_NVIC_SetPriority(USART1_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
  /* USER CODE BEGIN USART1_MspInit 1 */

  /* USER CODE END USART1_MspInit 1 */
  }
  else if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspInit 0 */

  /* USER CODE END USART2_MspInit 0 */

  /** Initializes the peripherals clock
  */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USART2;
    PeriphClkInitStruct.Usart234578ClockSelection = RCC_USART234578CLKSOURCE_D2PCLK1;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
      Error_Handler();
    }

    /* USART2 clock enable */
    __HAL_RCC_USART2_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    /**USART2 GPIO Configuration
    PA3     ------> USART2_RX
    PD5     ------> USART2_TX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /* USER CODE BEGIN USART2_MspInit 1 */

  /* USER CODE END USART2_MspInit 1 */
  }
}

void HAL_UART_MspDeInit(UART_HandleTypeDef* uartHandle)
{

  if(uartHandle->Instance==USART1)
  {
  /* USER CODE BEGIN USART1_MspDeInit 0 */

  /* USER CODE END USART1_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART1_CLK_DISABLE();

    /**USART1 GPIO Configuration
    PB14     ------> USART1_TX
    PA10     ------> USART1_RX
    */
    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_14);

    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_10);

    /* USART1 DMA DeInit */
    HAL_DMA_DeInit(uartHandle->hdmarx);
    HAL_DMA_DeInit(uartHandle->hdmatx);

    /* USART1 interrupt Deinit */
    HAL_NVIC_DisableIRQ(USART1_IRQn);
  /* USER CODE BEGIN USART1_MspDeInit 1 */

  /* USER CODE END USART1_MspDeInit 1 */
  }
  else if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspDeInit 0 */

  /* USER CODE END USART2_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART2_CLK_DISABLE();

    /**USART2 GPIO Configuration
    PA3     ------> USART2_RX
    PD5     ------> USART2_TX
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_3);

    HAL_GPIO_DeInit(GPIOD, GPIO_PIN_5);

  /* USER CODE BEGIN USART2_MspDeInit 1 */

  /* USER CODE END USART2_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */
#define FPGA_UART_TIMEOUT_MS 10U
#define FPGA_DDS_CLK_HZ 165000000ULL

uint8_t Ack = 0;
volatile Commandtypdef Command;

void UART_HandleLine(char *Line)
{
	Command_Judege(Line);
}

void UART_ParaData(uint8_t *Data, uint16_t len)
{
	for (uint16_t i = 0; i < len; i ++)
	{
		char ch = (char)Data[i];
		if ((ch == '\n') || (ch == '\r'))
		{
			/* Accept CR, LF and CRLF.  The second byte of CRLF sees an empty
			 * line and is ignored, so one terminal command produces one event. */
			if (cmd_index != 0U)
			{
				cmd_line[cmd_index] = '\0';
				UART_HandleLine(cmd_line);
				USART1_CommandRxStatus.LineCount++;
				cmd_index = 0U;
			}
		}
		else
		{
			if (cmd_index < CMD_LINE_SIZE - 1)
			{
				cmd_line[cmd_index ++] = ch;
			}
			else
			{
				cmd_index = 0;
				memset(cmd_line, 0, CMD_LINE_SIZE);
			}
		}
	}
}  

static HAL_StatusTypeDef USART1_CommandRx_Start(void)
{
	HAL_StatusTypeDef status;

	status = HAL_UARTEx_ReceiveToIdle_DMA(&huart1, USART1_RxBuff,
									 USART1_RX_DMA_SIZE);
	if (status == HAL_OK)
	{
		__HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
		USART1_RxRestartPending = 0U;
	}
	else
	{
		USART1_CommandRxStatus.RestartFailureCount++;
		USART1_RxRestartPending = 1U;
	}

	USART1_RxLastRestartTick = HAL_GetTick();
	return status;
}

void USART1_CommandRx_Init(void)
{
	USART1_AsyncTx_Init();
	memset(USART1_RxBuff, 0, sizeof(USART1_RxBuff));
	memset(cmd_line, 0, sizeof(cmd_line));
	cmd_index = 0U;
	USART1_RxRestartPending = 1U;
	(void)USART1_CommandRx_Start();
}

static void USART1_AsyncTx_Kick(void)
{
	uint16_t length;

	if ((USART1_TxBusy != 0U) || (USART1_TxHead == USART1_TxTail))
	{
		return;
	}

	if (USART1_TxHead > USART1_TxTail)
	{
		length = USART1_TxHead - USART1_TxTail;
	}
	else
	{
		length = USART1_TX_QUEUE_SIZE - USART1_TxTail;
	}

	USART1_TxActiveLength = length;
	USART1_TxBusy = 1U;
	if (HAL_UART_Transmit_DMA(&huart1, &USART1_TxQueue[USART1_TxTail],
							  length) != HAL_OK)
	{
		USART1_TxBusy = 0U;
		USART1_TxActiveLength = 0U;
		USART1_CommandRxStatus.TxDmaErrorCount++;
	}
}

void USART1_AsyncTx_Init(void)
{
	USART1_TxHead = 0U;
	USART1_TxTail = 0U;
	USART1_TxActiveLength = 0U;
	USART1_TxBusy = 0U;
	memset(USART1_TxQueue, 0, sizeof(USART1_TxQueue));
}

void USART1_AsyncTx_Write(const uint8_t *Data, uint32_t Size)
{
	uint32_t i;

	for (i = 0U; i < Size; i++)
	{
		uint16_t nextHead = (uint16_t)(USART1_TxHead + 1U);
		if (nextHead >= USART1_TX_QUEUE_SIZE)
		{
			nextHead = 0U;
		}

		if (nextHead == USART1_TxTail)
		{
			/* Diagnostics must never stall the realtime sample path.  If an
			 * unusually large report fills the queue, drop the remaining bytes
			 * and expose the count in EmulateStatus. */
			USART1_CommandRxStatus.TxDroppedByteCount += Size - i;
			break;
		}

		USART1_TxQueue[USART1_TxHead] = Data[i];
		USART1_TxHead = nextHead;
	}

	USART1_AsyncTx_Kick();
}

void USART1_AsyncTx_Complete(void)
{
	uint16_t tail = (uint16_t)(USART1_TxTail + USART1_TxActiveLength);

	if (tail >= USART1_TX_QUEUE_SIZE)
	{
		tail -= USART1_TX_QUEUE_SIZE;
	}
	USART1_TxTail = tail;
	USART1_TxActiveLength = 0U;
	USART1_TxBusy = 0U;
	USART1_AsyncTx_Kick();
}

void USART1_AsyncTx_Error(void)
{
	USART1_CommandRxStatus.TxDmaErrorCount++;
	USART1_TxTail = USART1_TxHead;
	USART1_TxActiveLength = 0U;
	USART1_TxBusy = 0U;
}

void USART1_CommandRx_Service(void)
{
	if ((USART1_RxRestartPending != 0U) &&
		(huart1.RxState == HAL_UART_STATE_READY) &&
		((HAL_GetTick() - USART1_RxLastRestartTick) >= 1U))
	{
		(void)USART1_CommandRx_Start();
	}
}

void USART1_CommandRx_Event(uint16_t Size)
{
	USART1_CommandRxStatus.RxEventCount++;
	UART_ParaData(USART1_RxBuff, Size);

	/* Normal-mode Receive-to-Idle has ended; arm it again immediately to
	 * minimize the gap before the next command.  Service() retries failures. */
	USART1_RxRestartPending = 1U;
	(void)USART1_CommandRx_Start();
}

void USART1_CommandRx_Error(uint32_t ErrorCode)
{
	USART1_CommandRxStatus.ErrorCount++;
	if ((ErrorCode & HAL_UART_ERROR_ORE) != 0U)
	{
		USART1_CommandRxStatus.OverrunCount++;
	}
	if ((ErrorCode & HAL_UART_ERROR_FE) != 0U)
	{
		USART1_CommandRxStatus.FrameErrorCount++;
	}
	if ((ErrorCode & HAL_UART_ERROR_NE) != 0U)
	{
		USART1_CommandRxStatus.NoiseErrorCount++;
	}

	/* Discard a possibly corrupted partial command.  HAL calls this callback
	 * after aborting the DMA transfer; the main loop rearms reception. */
	cmd_index = 0U;
	memset(cmd_line, 0, sizeof(cmd_line));
	USART1_RxRestartPending = 1U;
}

void USART_Send(uint8_t *Buff, uint32_t Size)
{
	USART1_AsyncTx_Write(Buff, Size);
}

static void FPGA_Send_Cmd(uint8_t cmd, uint32_t data)
{
	uint8_t buf[7];

	/* USART2 TX is temporarily reconfigured as the FPGA SPI chip select. */
	if (huart2.gState == HAL_UART_STATE_RESET)
	{
		return;
	}
	
	buf[0] = 0xA5;
	buf[1] = cmd;
	buf[2] = (uint8_t)((data >> 0) & 0xFFU);
	buf[3] = (uint8_t)((data >> 8) & 0xFFU);
	buf[4] = (uint8_t)((data >> 16) & 0xFFU);
	buf[5] = (uint8_t)((data >> 24) & 0xFFU);
	buf[6] = buf[0] ^ buf[1] ^ buf[2] ^ buf[3] ^ buf[4] ^ buf[5];
	
	HAL_UART_Transmit(&huart2, buf, sizeof(buf), FPGA_UART_TIMEOUT_MS);
}

void FPGA_Send_FreqWord(uint32_t word)
{
	FPGA_Send_Cmd(0x01, word);
}

void FPGA_Send_FreqHz(uint32_t freq_hz)
{
	uint64_t numerator = ((uint64_t)freq_hz << 32) + (FPGA_DDS_CLK_HZ / 2ULL);
	uint32_t word = (uint32_t)(numerator / FPGA_DDS_CLK_HZ);
	
	FPGA_Send_FreqWord(word);
}

void FPGA_Set_AmpPermille(uint16_t permille)
{
	uint32_t amp;
	
	if (permille > 1000U)
	{
		permille = 1000U;
	}
	
	amp = ((uint32_t)permille * 1024U + 500U) / 1000U;
	FPGA_Send_Cmd(0x03, amp);
}
/* USER CODE END 1 */
