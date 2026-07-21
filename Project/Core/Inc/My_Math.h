#ifndef __MY_MATH_H_
#define __MY_MATH_H_

#include <stdio.h>
#include "stm32h7xx_hal.h"
#include "arm_math.h"
#include "math.h"
#include "usart.h"
#include "AD9833.h"
#include "tim.h"
#include "adc.h"
#include "main.h"
#include "LMS.h"


#define Alpha	0.1
//#define Sweep_NUM	300
/*
 * 未知电路同步检波的固定参数。
 * TIM3当前以1 MHz触发双ADC；FPGA从1 kHz扫到200 kHz，频率步进50 Hz。
 */
#define FILTER_DETECT_SAMPLE_RATE_HZ   1000000.0f /* TIM3触发ADC1/ADC2的实际采样率，单位Hz。 */
#define FILTER_DETECT_SAMPLE_SIZE      1000U    /* 双ADC同步转换采样点数。 */
#define FILTER_SWEEP_START_HZ          1000U    /* FPGA扫频起点，单位Hz。 */
#define FILTER_SWEEP_END_HZ            200000U  /* FPGA扫频终点，单位Hz。 */
#define FILTER_SWEEP_STEP_HZ           50U      /* 相邻扫频点的频率间隔，单位Hz。 */
#define FILTER_SWEEP_POINT_COUNT       (((FILTER_SWEEP_END_HZ - FILTER_SWEEP_START_HZ) / FILTER_SWEEP_STEP_HZ) + 1U) /* 包含起点和终点，共3981点。 */
#define FILTER_ADC_FULL_SCALE          4095.0f  /* 12位ADC满量程码。 */
#define FILTER_ADC_REFERENCE_V         3.3f     /* ADC参考电压，用于采样码转电压。 */

extern arm_cfft_instance_f32 cfft_handler;
extern arm_cfft_instance_f32 cfft_handler_512;

extern volatile uint8_t adc1_done;	//ADC转换完成标志位
extern volatile uint8_t adc2_done;	//ADC2转换完成标志位
extern uint32_t Filter_LearningAdcTimeoutCount;
extern uint32_t Filter_LearningFailedFrequencyHz;
extern uint8_t Filter_LearningLastAdcError;
extern uint8_t Filter_LearningLmBudgetHit;
extern uint8_t Filter_LearningActive;
extern uint8_t Filter_LearningStage;
extern uint16_t Filter_LearningSweepIndex;
extern uint32_t Filter_LearningCurrentFrequencyHz;
extern uint8_t Filter_LearningAdc1Pending;
extern uint8_t Filter_LearningAdc2Pending;

/* 滤波器学习使用的双ADC原始码值与电压数组。 */
extern uint16_t Filter_ADC1Raw[FILTER_DETECT_SAMPLE_SIZE];
extern uint16_t Filter_ADC2Raw[FILTER_DETECT_SAMPLE_SIZE];
extern float Filter_ADC1Voltage[FILTER_DETECT_SAMPLE_SIZE];
extern float Filter_ADC2Voltage[FILTER_DETECT_SAMPLE_SIZE];

/* 每个扫频点的同步检波复数结果、峰峰值和幅值比。 */
extern float Filter_InputReal[FILTER_SWEEP_POINT_COUNT];
extern float Filter_InputImag[FILTER_SWEEP_POINT_COUNT];
extern float Filter_OutputReal[FILTER_SWEEP_POINT_COUNT];
extern float Filter_OutputImag[FILTER_SWEEP_POINT_COUNT];
extern float Filter_InputVpp[FILTER_SWEEP_POINT_COUNT];
extern float Filter_OutputVpp[FILTER_SWEEP_POINT_COUNT];
extern float Filter_Gain[FILTER_SWEEP_POINT_COUNT];


extern uint16_t ADC1_Buff[];
extern float ADC1_FFTIN[];
extern float ADC1_FFTOUT[];
extern float ADC1_Amp[];		//ADC1扫频各个频率分量的幅值

extern uint16_t ADC2_Buff[];
extern float ADC2_FFTIN[];
extern float ADC2_FFTOUT[];
extern float ADC2_Amp[];    	//ADC2扫频各个频率分量的幅值

typedef enum {
	Filter_Unknown = 0,
	Filter_LowPass,
	Filter_HighPass,
	Filter_BandPass,
	Filter_BandStop
} FilterType_t;

/*
 * 连续域二阶传递函数：
 * H(s) = (Numerator[0] + Numerator[1]s + Numerator[2]s^2) /
 *        (Denominator[0] + Denominator[1]s + Denominator[2]s^2)
 */
typedef struct {
	double Numerator[3];       /* 分子系数，按s^0、s^1、s^2排列。 */
	double Denominator[3];     /* 分母系数，按s^0、s^1、s^2排列。 */
	float ReferenceHz;         /* 拟合时用于频率归一化的参考频率。 */
	float RelativeError;       /* 全频段复数响应的相对均方根拟合误差。 */
	float MagnitudeError;      /* 幅值响应的相对均方根误差。 */
	float PhaseErrorDegrees;   /* 输出高于噪声门限时的相位均方根误差，单位度。 */
	float PassbandError;       /* -3 dB通带内复数响应的相对均方根误差。 */
	float StopbandError;       /* -20 dB阻带误差，相对全频段峰值归一化。 */
	uint16_t ValidPointCount;  /* 输入幅值有效、参与模型拟合的扫频点数。 */
	FilterType_t Type;         /* 拟合时采用的滤波器类型约束。 */
	uint8_t Valid;             /* 1表示拟合模型有效，0表示拟合失败。 */
} FilterTransferModel_t;

/*
 * 双线性变换后的二阶IIR：
 * y[n] = B0*x[n] + B1*x[n-1] + B2*x[n-2]
 *        - A1*y[n-1] - A2*y[n-2]
 */
typedef struct {
	double B0;
	double B1;
	double B2;
	double A1;
	double A2;
	float X1;                  /* 上一个输入样点，初始化为0。 */
	float X2;                  /* 上上个输入样点，初始化为0。 */
	float Y1;                  /* 上一个输出样点，初始化为0。 */
	float Y2;                  /* 上上个输出样点，初始化为0。 */
	float SampleRateHz;        /* 实时数字滤波器采样率。 */
	float PrewarpHz;           /* 双线性变换匹配的模拟特征频率。 */
	uint8_t Valid;             /* 1表示IIR系数有效。 */
} FilterIIRModel_t;

/* 每个频点的复数传递函数H(jw)=Y(jw)/X(jw)。 */
extern float Filter_TransferReal[FILTER_SWEEP_POINT_COUNT];
extern float Filter_TransferImag[FILTER_SWEEP_POINT_COUNT];
extern uint8_t Filter_TransferValid[FILTER_SWEEP_POINT_COUNT];

/* 全频段拟合得到的连续域模型和离散IIR模型。 */
extern FilterTransferModel_t Filter_TransferModel;
extern FilterIIRModel_t Filter_IIRModel;

typedef struct {
	float Amp;
	uint32_t Freq;
	uint16_t Index;
	uint8_t WaveType;
	float Phase;
}SignalPara_t;

typedef struct {
	float Ratio3rd;
	float Ratio5th;
}SignalRatio_t;

typedef enum{
//	Unknow = 0,
	Triangle = ((0 << 5) | (1 << 1) | (0 << 3)),//计算得2
	Sine = ((0 << 5) | (0 << 1) | (0 << 3)),//计算得0
	}WaveformType_t;
	
	
void Math_FFT(uint16_t *ADC_Buff, float *FFT_IN,  float *FFT_OUT, float *FFT_Complex, uint16_t Sample_Size);	
SignalPara_t Math_CaculatePhase(float *FeedbackSignalAmp, float *FeedbackFFT_INPlural, uint16_t Sample_Size);					  
void Math_FindMaxAndSecondMaxFreqAndAmp(float *FFT_OUT, SignalPara_t *pFirst, SignalPara_t *pSecond, uint16_t Sample_Size);
SignalPara_t Math_Get3rdHarmonicPara(float *FFT_OUT, SignalPara_t *p, uint16_t Sample_Size);
SignalPara_t Math_Get5thHarmonicPara(float *FFT_OUT, SignalPara_t *p, uint16_t Sample_Size);
float Math_LowPassFilter(float Last_val, float Curr_val);					  
SignalRatio_t Math_CaculateRatio(SignalPara_t *Signal, SignalPara_t *Harmonic3rd, SignalPara_t *Harmonic5th);
WaveformType_t Math_WaveformJudegeSecond(SignalPara_t *FirstSignal, SignalRatio_t *FirstRatio, SignalPara_t *SecondSignal, SignalRatio_t *SecondRatio);
WaveformType_t Math_Math_WaveformJudegeFirst(SignalRatio_t *FirstRatio);
	
void Math_Feedback_SeparateChannel(uint16_t *Mix_Buff, float *FeedbackFFT_INFirst,
                                   float *FeedbackFFT_INSecond, uint16_t Sample_Size);
void Math_Feedback_FFTAndExtractPhase(SignalPara_t *pSignal, float *FFT_IN,
                                      float *FFT_OUT, uint16_t Sample_Size);
void Math_PreFFT(uint16_t *ADC_Buff, float *FFT_IN, uint16_t Sample_Size);
float Math_GetFreqAmp(float *FFT_OUT, uint16_t Sample_Size);
FilterType_t Math_JudegeFilter(void);
uint8_t Math_StartADCSynchronousConversion(void);
void Math_ConvertADCToVoltage(uint16_t *ADCRaw, float DCOffsetV);
void Math_SynchronousDetection(uint32_t FrequencyHz, uint16_t SweepIndex);
void Math_CalculateVpp(uint16_t SweepIndex);
uint8_t Math_CalculateTransferPoint(uint16_t SweepIndex);
uint8_t Math_FitTransferModel(FilterType_t FilterType);
uint8_t Math_DiscretizeTransferModel(float SampleRateHz);


#endif
