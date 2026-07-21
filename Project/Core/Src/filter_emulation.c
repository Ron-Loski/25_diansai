#include "filter_emulation.h"

#include "AD9833.h"
#include "My_Math.h"
#include "adc.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* This file must use the Keil per-file O3 setting.  At the project default
 * optimization level the double-precision IIR cannot meet the 1.25 MS/s
 * block deadline.  The matching define is deliberately supplied by the same
 * per-file option, so a stale uVision session fails the build instead of
 * silently producing an underperforming image. */
#ifndef FILTER_EMULATION_O3
#error "filter_emulation.c requires per-file O3; reload Project.uvprojx"
#endif

#define FILTER_INPUT_BIAS_V          1.0
#define FILTER_OUTPUT_BIAS_V         1.0
#define FILTER_DAC_MAX_V             2.4
#define FILTER_DAC_ZERO_CODE         8339U
#define FILTER_DAC_TOP_CODE          15955U
#define FILTER_DAC_CODE_SPAN         (FILTER_DAC_TOP_CODE - FILTER_DAC_ZERO_CODE)
#define FILTER_ADC_FULL_SCALE_CODE   4095U
#define FILTER_BYPASS_ADC_MAX_CODE   2978U
#define FILTER_BYPASS_SCALE_NUM      (FILTER_DAC_CODE_SPAN * 11U)
#define FILTER_BYPASS_SCALE_DEN      (FILTER_ADC_FULL_SCALE_CODE * 8U)
#define FILTER_BLOCK_CYCLE_BUDGET    49152UL
#define FILTER_DIAGNOSTIC_TWO_PI     6.28318530717958647692

#define FILTER_START_STAGE_IDLE       0U
#define FILTER_START_STAGE_ENTER      1U
#define FILTER_START_STAGE_SPI        2U
#define FILTER_START_STAGE_ADC_CONFIG 3U
#define FILTER_START_STAGE_ADC_DMA    4U
#define FILTER_START_STAGE_TIMER      5U
#define FILTER_START_STAGE_RUNNING    6U
#define FILTER_START_STAGE_FAILED     0x80000000UL

#define FILTER_STREAM_CS_PORT        GPIOD
#define FILTER_STREAM_CS_PIN         GPIO_PIN_5

#if defined(__GNUC__) || defined(__ARMCC_VERSION)
#define DMA_RAM __attribute__((section("DMA_RAM"), aligned(32)))
#else
#define DMA_RAM
#endif

DMA_RAM static uint16_t FilterRuntimeAdcBuffer[FILTER_RUNTIME_BUFFER_SAMPLES];
DMA_RAM static uint16_t FilterRuntimeSpiWords[FILTER_RUNTIME_BUFFER_SAMPLES];

FilterEmulationStatus_t FilterEmulation_Status = {0};

typedef struct
{
  double B0;
  double B1;
  double B2;
  double A1;
  double A2;
  double S1;
  double S2;
} RuntimeBiquad_t;

static RuntimeBiquad_t RuntimeBiquad;
static uint8_t RuntimeTestPhase;
static uint8_t RuntimeReadyMask;
static volatile uint8_t RuntimePendingMask;
static volatile uint8_t RuntimeSpiFreeMask;
static uint8_t RuntimeNextHalf;

/* 25 samples per period at 1.25 MS/s gives exactly 50 kHz.  The table is a
 * calibrated 1 Vpp sine centered at 1 V and exercises the normal frame,
 * SPI-DMA and FPGA stream path without using ADC sample values. */
static const uint16_t RuntimeTestSine50k[25] =
{
  11512U, 11907U, 12277U, 12598U, 12852U,
  13021U, 13096U, 13071U, 12948U, 12735U,
  12445U, 12096U, 11711U, 11313U, 10928U,
  10580U, 10290U, 10077U,  9954U,  9929U,
  10003U, 10173U, 10426U, 10748U, 11118U
};

static void FilterEmulation_SetStartFailure(void)
{
  FilterEmulation_Status.StartStage |= FILTER_START_STAGE_FAILED;
}

static void FilterEmulation_SetChipSelect(GPIO_PinState State)
{
  HAL_GPIO_WritePin(FILTER_STREAM_CS_PORT, FILTER_STREAM_CS_PIN, State);
}

static void FilterEmulation_ConfigureCsGpio(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  (void)HAL_UART_DeInit(&huart2);
  __HAL_RCC_GPIOD_CLK_ENABLE();
  FilterEmulation_SetChipSelect(GPIO_PIN_SET);
  GPIO_InitStruct.Pin = FILTER_STREAM_CS_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(FILTER_STREAM_CS_PORT, &GPIO_InitStruct);
}

static void FilterEmulation_RestoreUart(void)
{
  FilterEmulation_SetChipSelect(GPIO_PIN_SET);
  HAL_GPIO_DeInit(FILTER_STREAM_CS_PORT, FILTER_STREAM_CS_PIN);
  MX_USART2_UART_Init();
}

static HAL_StatusTypeDef FilterEmulation_ConfigureAdc(uint32_t DmaMode,
                                                      uint32_t DataManagement,
                                                      uint32_t MultiMode)
{
  ADC_MultiModeTypeDef multimode = {0};

  (void)HAL_ADC_Stop_DMA(&hadc1);
  (void)HAL_DMA_DeInit(&hdma_adc1);
  hdma_adc1.Init.Mode = DmaMode;
  if (HAL_DMA_Init(&hdma_adc1) != HAL_OK)
  {
    return HAL_ERROR;
  }
  __HAL_LINKDMA(&hadc1, DMA_Handle, hdma_adc1);

  hadc1.Init.ConversionDataManagement = DataManagement;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    return HAL_ERROR;
  }

  multimode.Mode = MultiMode;
  multimode.DualModeData = ADC_DUALMODEDATAFORMAT_DISABLED;
  multimode.TwoSamplingDelay = ADC_TWOSAMPLINGDELAY_1CYCLE;
  return HAL_ADCEx_MultiModeConfigChannel(&hadc1, &multimode);
}

static void FilterEmulation_SetTimerPeriod(uint32_t Period)
{
  (void)HAL_TIM_Base_Stop(&htim3);
  __HAL_TIM_SET_AUTORELOAD(&htim3, Period - 1U);
  __HAL_TIM_SET_COUNTER(&htim3, 0U);
  (void)HAL_TIM_GenerateEvent(&htim3, TIM_EVENTSOURCE_UPDATE);
}

static double FilterEmulation_ProcessIir(double Input)
{
  double output = RuntimeBiquad.B0 * Input + RuntimeBiquad.S1;
  double nextS1 = RuntimeBiquad.B1 * Input - RuntimeBiquad.A1 * output +
                  RuntimeBiquad.S2;
  double nextS2 = RuntimeBiquad.B2 * Input - RuntimeBiquad.A2 * output;

  RuntimeBiquad.S1 = nextS1;
  RuntimeBiquad.S2 = nextS2;
  return output;
}

uint16_t FilterEmulation_VoltageToDacCode(double Voltage)
{
  double scaled;

  if (!isfinite(Voltage))
  {
    return FILTER_DAC_ZERO_CODE;
  }
  if (Voltage <= 0.0)
  {
    return FILTER_DAC_ZERO_CODE;
  }
  if (Voltage >= FILTER_DAC_MAX_V)
  {
    return FILTER_DAC_TOP_CODE;
  }

  scaled = (double)FILTER_DAC_ZERO_CODE +
           Voltage * (double)(FILTER_DAC_TOP_CODE - FILTER_DAC_ZERO_CODE) /
           FILTER_DAC_MAX_V;
  return (uint16_t)(scaled + 0.5);
}

static uint16_t FilterEmulation_BypassAdcToDacCode(uint16_t AdcCode)
{
  uint32_t scaled;

  if (AdcCode > FILTER_BYPASS_ADC_MAX_CODE)
  {
    return FILTER_DAC_TOP_CODE;
  }

  /* In bypass, input and output bias cancel exactly.  With 3.3 V ADC and
   * 2.4 V DAC spans, Vin / 2.4 = AdcCode * 11 / (4095 * 8). */
  scaled = (uint32_t)AdcCode * FILTER_BYPASS_SCALE_NUM;
  scaled = (scaled + (FILTER_BYPASS_SCALE_DEN / 2U)) /
           FILTER_BYPASS_SCALE_DEN;
  return (uint16_t)(FILTER_DAC_ZERO_CODE + scaled);
}

uint16_t FilterEmulation_PackSampleWord(uint16_t DacCode)
{
  uint16_t sample = DacCode & 0x3FFFU;
  uint16_t value = sample;
  uint16_t parity;

  /* Fixed-cost parity fold avoids a data-dependent 0..14 iteration loop. */
  value ^= value >> 8;
  value ^= value >> 4;
  value ^= value >> 2;
  value ^= value >> 1;
  parity = value & 1U;

  return (uint16_t)((parity << 14) | sample);
}

static void FilterEmulation_ProcessBlock(uint16_t StartIndex)
{
  uint16_t i;
  uint32_t startCycles = DWT->CYCCNT;

  if (FilterEmulation_Status.Mode == FILTER_EMULATION_BYPASS)
  {
    for (i = StartIndex; i < (StartIndex + FILTER_RUNTIME_HALF_SAMPLES); i++)
    {
      uint16_t adcCode = FilterRuntimeAdcBuffer[i];
      uint16_t dacCode;

      if (adcCode > FILTER_BYPASS_ADC_MAX_CODE)
      {
        FilterEmulation_Status.SaturationCount++;
      }
      dacCode = FilterEmulation_BypassAdcToDacCode(adcCode);
      FilterRuntimeSpiWords[i] = FilterEmulation_PackSampleWord(dacCode);
    }
  }
  else if (FilterEmulation_Status.Mode == FILTER_EMULATION_SPI_TEST_50K)
  {
    for (i = StartIndex; i < (StartIndex + FILTER_RUNTIME_HALF_SAMPLES); i++)
    {
      uint16_t dacCode = RuntimeTestSine50k[RuntimeTestPhase];

      RuntimeTestPhase++;
      if (RuntimeTestPhase >= 25U)
      {
        RuntimeTestPhase = 0U;
      }
      FilterRuntimeSpiWords[i] = FilterEmulation_PackSampleWord(dacCode);
    }
  }
  else if (FilterEmulation_Status.Mode == FILTER_EMULATION_SPI_TEST_DC)
  {
    const uint16_t dcWord = FilterEmulation_PackSampleWord(11512U);

    for (i = StartIndex; i < (StartIndex + FILTER_RUNTIME_HALF_SAMPLES); i++)
    {
      FilterRuntimeSpiWords[i] = dcWord;
    }
  }
  else
  {
    for (i = StartIndex; i < (StartIndex + FILTER_RUNTIME_HALF_SAMPLES); i++)
    {
      double inputVoltage = (double)FilterRuntimeAdcBuffer[i] *
                            FILTER_ADC_REFERENCE_V / FILTER_ADC_FULL_SCALE;
      double inputAc = inputVoltage - FILTER_INPUT_BIAS_V;
      double outputAc = FilterEmulation_ProcessIir(inputAc);
      double outputVoltage;
      uint16_t dacCode;

      if (!isfinite(outputAc))
      {
        FilterEmulation_Status.NumericErrorCount++;
        outputAc = 0.0;
        RuntimeBiquad.S1 = 0.0;
        RuntimeBiquad.S2 = 0.0;
      }

      outputVoltage = outputAc + FILTER_OUTPUT_BIAS_V;
      if ((outputVoltage < 0.0) || (outputVoltage > FILTER_DAC_MAX_V))
      {
        FilterEmulation_Status.SaturationCount++;
      }
      dacCode = FilterEmulation_VoltageToDacCode(outputVoltage);
      FilterRuntimeSpiWords[i] = FilterEmulation_PackSampleWord(dacCode);
    }
  }

  {
    uint32_t elapsed = DWT->CYCCNT - startCycles;
    if (elapsed > FilterEmulation_Status.MaxBlockCycles)
    {
      FilterEmulation_Status.MaxBlockCycles = elapsed;
    }
    if (elapsed >= FILTER_BLOCK_CYCLE_BUDGET)
    {
      FilterEmulation_Status.DeadlineMissCount++;
    }
  }
  FilterEmulation_Status.ProcessedBlocks++;
}

static void FilterEmulation_StartSpiWhenReady(void)
{
  if ((RuntimeReadyMask == 0x03U) &&
      (FilterEmulation_Status.StreamStarted == 0U))
  {
    FilterEmulation_SetChipSelect(GPIO_PIN_RESET);
    if (HAL_SPI_Transmit_DMA(&hspi2, (uint8_t *)FilterRuntimeSpiWords,
                             FILTER_RUNTIME_BUFFER_SAMPLES) == HAL_OK)
    {
      FilterEmulation_Status.StreamStarted = 1U;
      /* Both halves are now owned by circular SPI DMA.  A half becomes
       * writable only after its corresponding DMA completion callback. */
      RuntimeSpiFreeMask = 0U;
    }
    else
    {
      FilterEmulation_SetChipSelect(GPIO_PIN_SET);
      FilterEmulation_Status.DmaErrorCount++;
    }
  }
}

void FilterEmulation_Init(void)
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  FilterEmulation_Status.Mode = FILTER_EMULATION_STOPPED;
  FilterEmulation_Status.StartStage = FILTER_START_STAGE_IDLE;
}

HAL_StatusTypeDef FilterEmulation_Start(FilterEmulationMode_t Mode)
{
  if ((Mode != FILTER_EMULATION_BYPASS) &&
      (Mode != FILTER_EMULATION_IIR) &&
      (Mode != FILTER_EMULATION_SPI_TEST_50K) &&
      (Mode != FILTER_EMULATION_SPI_TEST_DC))
  {
    return HAL_ERROR;
  }

  FilterEmulation_Stop();
  if ((Mode == FILTER_EMULATION_IIR) &&
      (Math_DiscretizeTransferModel(FILTER_RUNTIME_SAMPLE_RATE_HZ) == 0U))
  {
    return HAL_ERROR;
  }

  memset((void *)&FilterEmulation_Status, 0, sizeof(FilterEmulation_Status));
  FilterEmulation_Status.StartStage = FILTER_START_STAGE_ENTER;
  memset(FilterRuntimeAdcBuffer, 0, sizeof(FilterRuntimeAdcBuffer));
  memset(FilterRuntimeSpiWords, 0, sizeof(FilterRuntimeSpiWords));
  memset(&RuntimeBiquad, 0, sizeof(RuntimeBiquad));
  RuntimeTestPhase = 0U;
  RuntimeReadyMask = 0U;
  RuntimePendingMask = 0U;
  RuntimeSpiFreeMask = 0U;
  RuntimeNextHalf = 0U;

  if (Mode == FILTER_EMULATION_IIR)
  {
    RuntimeBiquad.B0 = Filter_IIRModel.B0;
    RuntimeBiquad.B1 = Filter_IIRModel.B1;
    RuntimeBiquad.B2 = Filter_IIRModel.B2;
    RuntimeBiquad.A1 = Filter_IIRModel.A1;
    RuntimeBiquad.A2 = Filter_IIRModel.A2;
  }

  (void)HAL_TIM_Base_Stop(&htim3);
  (void)HAL_ADC_Stop_DMA(&hadc1);
  (void)HAL_ADC_Stop_DMA(&hadc2);
  AD98332_FSYNC_SET();
  FilterEmulation_ConfigureCsGpio();

  FilterEmulation_Status.StartStage = FILTER_START_STAGE_SPI;
  if (SPI2_ConfigureStreamMode() != HAL_OK)
  {
    FilterEmulation_SetStartFailure();
    FilterEmulation_RestoreUart();
    return HAL_ERROR;
  }
  FilterEmulation_Status.StartStage = FILTER_START_STAGE_ADC_CONFIG;
  if (FilterEmulation_ConfigureAdc(DMA_CIRCULAR,
                                   ADC_CONVERSIONDATA_DMA_CIRCULAR,
                                   ADC_MODE_INDEPENDENT) != HAL_OK)
  {
    FilterEmulation_SetStartFailure();
    (void)SPI2_ConfigureCommandMode();
    FilterEmulation_RestoreUart();
    return HAL_ERROR;
  }

  FilterEmulation_SetTimerPeriod(192U);
  FilterEmulation_Status.Mode = Mode;
  FilterEmulation_Status.StartStage = FILTER_START_STAGE_ADC_DMA;
  if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)FilterRuntimeAdcBuffer,
                        FILTER_RUNTIME_BUFFER_SAMPLES) != HAL_OK)
  {
    uint32_t failedStage = FilterEmulation_Status.StartStage |
                           FILTER_START_STAGE_FAILED;
    FilterEmulation_Stop();
    FilterEmulation_Status.StartStage = failedStage;
    return HAL_ERROR;
  }
  FilterEmulation_Status.StartStage = FILTER_START_STAGE_TIMER;
  if (HAL_TIM_Base_Start(&htim3) != HAL_OK)
  {
    uint32_t failedStage = FilterEmulation_Status.StartStage |
                           FILTER_START_STAGE_FAILED;
    FilterEmulation_Stop();
    FilterEmulation_Status.StartStage = failedStage;
    return HAL_ERROR;
  }

  FilterEmulation_Status.StartStage = FILTER_START_STAGE_RUNNING;
  return HAL_OK;
}

void FilterEmulation_Stop(void)
{
  if (FilterEmulation_Status.Mode == FILTER_EMULATION_STOPPED)
  {
    return;
  }

  FilterEmulation_Status.Mode = FILTER_EMULATION_STOPPED;
  FilterEmulation_SetChipSelect(GPIO_PIN_SET);
  (void)HAL_TIM_Base_Stop(&htim3);
  (void)HAL_ADC_Stop_DMA(&hadc1);
  (void)HAL_SPI_DMAStop(&hspi2);

  (void)FilterEmulation_ConfigureAdc(DMA_NORMAL,
                                     ADC_CONVERSIONDATA_DMA_ONESHOT,
                                     ADC_DUALMODE_REGSIMULT);
  FilterEmulation_SetTimerPeriod(240U);
  (void)SPI2_ConfigureCommandMode();
  FilterEmulation_RestoreUart();
  FilterEmulation_Status.StreamStarted = 0U;
  RuntimePendingMask = 0U;
  RuntimeSpiFreeMask = 0U;
  FilterEmulation_Status.StartStage = FILTER_START_STAGE_IDLE;
}

uint8_t FilterEmulation_IsRunning(void)
{
  return (FilterEmulation_Status.Mode != FILTER_EMULATION_STOPPED) ? 1U : 0U;
}

void FilterEmulation_ADC_HalfComplete(void)
{
  if (FilterEmulation_IsRunning() != 0U)
  {
    if ((RuntimePendingMask & 0x01U) != 0U)
    {
      FilterEmulation_Status.PendingOverrunCount++;
    }
    RuntimePendingMask |= 0x01U;
  }
}

void FilterEmulation_ADC_Complete(void)
{
  if (FilterEmulation_IsRunning() != 0U)
  {
    if ((RuntimePendingMask & 0x02U) != 0U)
    {
      FilterEmulation_Status.PendingOverrunCount++;
    }
    RuntimePendingMask |= 0x02U;
  }
}

void FilterEmulation_Service(void)
{
  uint8_t pendingBit;
  uint16_t startIndex;
  uint32_t primask;

  if (FilterEmulation_IsRunning() == 0U)
  {
    return;
  }

  pendingBit = (RuntimeNextHalf == 0U) ? 0x01U : 0x02U;

  /* Protect the read/clear operation from an ADC DMA callback.  Interrupts
   * remain masked for only a few instructions; all sample processing happens
   * after restoring the previous interrupt state. */
  primask = __get_PRIMASK();
  __disable_irq();
  if ((RuntimePendingMask & pendingBit) == 0U)
  {
    if (RuntimePendingMask == 0U)
    {
      if (primask == 0U)
      {
        __enable_irq();
      }
      return;
    }

    /* An unexpected half means at least one callback was delayed or lost.
     * Process the available half and resynchronize instead of deadlocking. */
    pendingBit = ((RuntimePendingMask & 0x01U) != 0U) ? 0x01U : 0x02U;
    RuntimeNextHalf = (pendingBit == 0x01U) ? 0U : 1U;
    FilterEmulation_Status.PendingOverrunCount++;
  }

  /* Once circular SPI DMA is running, never rewrite a half-buffer until DMA
   * has finished reading it.  Without this ownership check the output can
   * contain a mixture of the old and new blocks (visible as waveform tearing). */
  if ((FilterEmulation_Status.StreamStarted != 0U) &&
      ((RuntimeSpiFreeMask & pendingBit) == 0U))
  {
    if (primask == 0U)
    {
      __enable_irq();
    }
    return;
  }
  RuntimePendingMask &= (uint8_t)~pendingBit;
  RuntimeSpiFreeMask &= (uint8_t)~pendingBit;
  if (primask == 0U)
  {
    __enable_irq();
  }

  startIndex = (RuntimeNextHalf == 0U) ? 0U : FILTER_RUNTIME_HALF_SAMPLES;
  FilterEmulation_ProcessBlock(startIndex);
  RuntimeReadyMask |= pendingBit;
  RuntimeNextHalf ^= 1U;
  FilterEmulation_StartSpiWhenReady();
}

void FilterEmulation_ADC_Error(void)
{
  if (FilterEmulation_IsRunning() != 0U)
  {
    FilterEmulation_Status.DmaErrorCount++;
  }
}

void FilterEmulation_SPI_HalfComplete(void)
{
  if ((FilterEmulation_IsRunning() != 0U) &&
      (FilterEmulation_Status.StreamStarted != 0U))
  {
    RuntimeSpiFreeMask |= 0x01U;
  }
}

void FilterEmulation_SPI_Complete(void)
{
  if ((FilterEmulation_IsRunning() != 0U) &&
      (FilterEmulation_Status.StreamStarted != 0U))
  {
    RuntimeSpiFreeMask |= 0x02U;
  }
}

void FilterEmulation_SPI_Error(void)
{
  if (FilterEmulation_IsRunning() != 0U)
  {
    FilterEmulation_Status.DmaErrorCount++;
  }
}

static const char *FilterEmulation_FilterTypeName(FilterType_t Type)
{
  switch (Type)
  {
    case Filter_LowPass:  return "LOWPASS";
    case Filter_HighPass: return "HIGHPASS";
    case Filter_BandPass: return "BANDPASS";
    case Filter_BandStop: return "BANDSTOP";
    default:              return "UNKNOWN";
  }
}

static uint8_t FilterEmulation_EvaluateFit(uint32_t FrequencyHz,
                                           double *Magnitude,
                                           double *PhaseDegrees)
{
  double omega;
  double omegaSquared;
  double numeratorReal;
  double numeratorImag;
  double denominatorReal;
  double denominatorImag;
  double denominatorMagnitudeSquared;
  double fittedReal;
  double fittedImag;

  if ((Filter_TransferModel.Valid == 0U) ||
      (Magnitude == NULL) || (PhaseDegrees == NULL))
  {
    return 0U;
  }

  omega = FILTER_DIAGNOSTIC_TWO_PI * (double)FrequencyHz;
  omegaSquared = omega * omega;
  numeratorReal = Filter_TransferModel.Numerator[0] -
                  Filter_TransferModel.Numerator[2] * omegaSquared;
  numeratorImag = Filter_TransferModel.Numerator[1] * omega;
  denominatorReal = Filter_TransferModel.Denominator[0] -
                    Filter_TransferModel.Denominator[2] * omegaSquared;
  denominatorImag = Filter_TransferModel.Denominator[1] * omega;
  denominatorMagnitudeSquared = denominatorReal * denominatorReal +
                                denominatorImag * denominatorImag;
  if (denominatorMagnitudeSquared <= 1.0e-24)
  {
    return 0U;
  }

  fittedReal = (numeratorReal * denominatorReal +
                numeratorImag * denominatorImag) /
               denominatorMagnitudeSquared;
  fittedImag = (numeratorImag * denominatorReal -
                numeratorReal * denominatorImag) /
               denominatorMagnitudeSquared;
  *Magnitude = hypot(fittedReal, fittedImag);
  *PhaseDegrees = atan2(fittedImag, fittedReal) *
                  180.0 / 3.14159265358979323846;
  return 1U;
}

static void FilterEmulation_PrintFitDiagnostics(void)
{
  static const uint32_t DiagnosticFrequencyHz[] =
  {
    1000U, 5000U, 10000U, 20000U,
    50000U, 100000U, 150000U, 200000U
  };
  uint32_t i;

  printf("EMULATE_FIT_MODEL,valid=%u,type=%u,type_name=%s,ref_hz=%f,num_b0=%.9e,num_b1=%.9e,num_b2=%.9e,den_a0=%.9e,den_a1=%.9e,den_a2=%.9e\r\n",
         (unsigned int)Filter_TransferModel.Valid,
         (unsigned int)Filter_TransferModel.Type,
         FilterEmulation_FilterTypeName(Filter_TransferModel.Type),
         (double)Filter_TransferModel.ReferenceHz,
         Filter_TransferModel.Numerator[0],
         Filter_TransferModel.Numerator[1],
         Filter_TransferModel.Numerator[2],
         Filter_TransferModel.Denominator[0],
         Filter_TransferModel.Denominator[1],
         Filter_TransferModel.Denominator[2]);

  for (i = 0U;
       i < (sizeof(DiagnosticFrequencyHz) / sizeof(DiagnosticFrequencyHz[0]));
       i++)
  {
    uint32_t frequencyHz = DiagnosticFrequencyHz[i];
    uint16_t sweepIndex = (uint16_t)((frequencyHz - FILTER_SWEEP_START_HZ) /
                                     FILTER_SWEEP_STEP_HZ);
    double measuredMagnitude;
    double measuredPhaseDegrees;
    double fittedMagnitude;
    double fittedPhaseDegrees;

    if ((sweepIndex >= FILTER_SWEEP_POINT_COUNT) ||
        (Filter_TransferValid[sweepIndex] == 0U) ||
        (FilterEmulation_EvaluateFit(frequencyHz, &fittedMagnitude,
                                    &fittedPhaseDegrees) == 0U))
    {
      printf("EMULATE_FIT_POINT,freq_hz=%lu,valid=0\r\n",
             (unsigned long)frequencyHz);
      continue;
    }

    measuredMagnitude = hypot((double)Filter_TransferReal[sweepIndex],
                              (double)Filter_TransferImag[sweepIndex]);
    measuredPhaseDegrees = atan2((double)Filter_TransferImag[sweepIndex],
                                 (double)Filter_TransferReal[sweepIndex]) *
                           180.0 / 3.14159265358979323846;
    printf("EMULATE_FIT_POINT,freq_hz=%lu,valid=1,meas_mag=%f,meas_phase=%f,fit_mag=%f,fit_phase=%f\r\n",
           (unsigned long)frequencyHz,
           measuredMagnitude,
           measuredPhaseDegrees,
           fittedMagnitude,
           fittedPhaseDegrees);
  }
}

void FilterEmulation_PrintStatus(void)
{
  printf("EMULATE_STATUS,mode=%u,stream=%u,start_stage=%lu,pending=%u,spi_free=%u,blocks=%lu,pending_overrun=%lu,sat=%lu,numeric=%lu,dma=%lu,deadline=%lu,max_cycles=%lu,fit_type=%u,fit_error=%f,fit_mag_error=%f,fit_phase_error=%f,fit_passband_error=%f,fit_stopband_error=%f,fit_valid_points=%u,study_active=%u,study_stage=%u,study_index=%u,study_freq=%lu,adc1_pending=%u,adc2_pending=%u,study_failed_freq=%lu,study_adc_timeouts=%lu,lm_budget_hit=%u,uart_lines=%lu,uart_err=%lu,uart_ore=%lu,uart_restart=%lu,uart_tx_err=%lu,uart_tx_drop=%lu\r\n",
         (unsigned int)FilterEmulation_Status.Mode,
         (unsigned int)FilterEmulation_Status.StreamStarted,
         (unsigned long)FilterEmulation_Status.StartStage,
         (unsigned int)RuntimePendingMask,
         (unsigned int)RuntimeSpiFreeMask,
         (unsigned long)FilterEmulation_Status.ProcessedBlocks,
         (unsigned long)FilterEmulation_Status.PendingOverrunCount,
         (unsigned long)FilterEmulation_Status.SaturationCount,
         (unsigned long)FilterEmulation_Status.NumericErrorCount,
         (unsigned long)FilterEmulation_Status.DmaErrorCount,
         (unsigned long)FilterEmulation_Status.DeadlineMissCount,
         (unsigned long)FilterEmulation_Status.MaxBlockCycles,
         (unsigned int)Filter_TransferModel.Type,
         (double)Filter_TransferModel.RelativeError,
         (double)Filter_TransferModel.MagnitudeError,
         (double)Filter_TransferModel.PhaseErrorDegrees,
         (double)Filter_TransferModel.PassbandError,
         (double)Filter_TransferModel.StopbandError,
         (unsigned int)Filter_TransferModel.ValidPointCount,
         (unsigned int)Filter_LearningActive,
         (unsigned int)Filter_LearningStage,
         (unsigned int)Filter_LearningSweepIndex,
         (unsigned long)Filter_LearningCurrentFrequencyHz,
         (unsigned int)Filter_LearningAdc1Pending,
         (unsigned int)Filter_LearningAdc2Pending,
         (unsigned long)Filter_LearningFailedFrequencyHz,
         (unsigned long)Filter_LearningAdcTimeoutCount,
         (unsigned int)Filter_LearningLmBudgetHit,
         (unsigned long)USART1_CommandRxStatus.LineCount,
         (unsigned long)USART1_CommandRxStatus.ErrorCount,
         (unsigned long)USART1_CommandRxStatus.OverrunCount,
         (unsigned long)USART1_CommandRxStatus.RestartFailureCount,
         (unsigned long)USART1_CommandRxStatus.TxDmaErrorCount,
         (unsigned long)USART1_CommandRxStatus.TxDroppedByteCount);

  /* 多行浮点诊断只在流停止时输出，避免影响1.25 MS/s实时路径。 */
  if ((FilterEmulation_IsRunning() == 0U) &&
      (Filter_LearningActive == 0U))
  {
    FilterEmulation_PrintFitDiagnostics();
  }
}
