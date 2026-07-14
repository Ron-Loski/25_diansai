#ifndef __FILTER_EMULATION_H
#define __FILTER_EMULATION_H

#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILTER_RUNTIME_SAMPLE_RATE_HZ 1250000.0f
#define FILTER_RUNTIME_BUFFER_SAMPLES 256U
#define FILTER_RUNTIME_HALF_SAMPLES   (FILTER_RUNTIME_BUFFER_SAMPLES / 2U)

typedef enum
{
  FILTER_EMULATION_STOPPED = 0,
  FILTER_EMULATION_BYPASS,
  FILTER_EMULATION_IIR,
  FILTER_EMULATION_SPI_TEST_50K,
  FILTER_EMULATION_SPI_TEST_DC
} FilterEmulationMode_t;

typedef struct
{
  volatile FilterEmulationMode_t Mode;
  volatile uint32_t StartStage;
  volatile uint32_t ProcessedBlocks;
  volatile uint32_t PendingOverrunCount;
  volatile uint32_t SaturationCount;
  volatile uint32_t NumericErrorCount;
  volatile uint32_t DmaErrorCount;
  volatile uint32_t DeadlineMissCount;
  volatile uint32_t MaxBlockCycles;
  volatile uint8_t StreamStarted;
} FilterEmulationStatus_t;

extern FilterEmulationStatus_t FilterEmulation_Status;

void FilterEmulation_Init(void);
HAL_StatusTypeDef FilterEmulation_Start(FilterEmulationMode_t Mode);
void FilterEmulation_Stop(void);
void FilterEmulation_Service(void);
void FilterEmulation_PrintStatus(void);
uint8_t FilterEmulation_IsRunning(void);
void FilterEmulation_ADC_HalfComplete(void);
void FilterEmulation_ADC_Complete(void);
void FilterEmulation_ADC_Error(void);
void FilterEmulation_SPI_HalfComplete(void);
void FilterEmulation_SPI_Complete(void);
void FilterEmulation_SPI_Error(void);

/* Pure helpers are public so the stream word and IIR math can be self-tested. */
uint16_t FilterEmulation_VoltageToDacCode(double Voltage);
uint16_t FilterEmulation_PackSampleWord(uint16_t DacCode);

#ifdef __cplusplus
}
#endif

#endif
