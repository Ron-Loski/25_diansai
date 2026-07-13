#include "My_Math.h"
#include <string.h>

float Threshold11 = 0.0f;
float Threshold12 = 0.017f;
float Threshold21 = 0.0f;
float Threshold22 = 0.015;
float Threshold31 = 0.0f;
float Threshold32 = 0.04f;

float Threshold4 = 0.0427f;

/* ADC1采集滤波器输入、ADC2采集滤波器输出；原始码值和电压值分别保存。 */
__attribute__((aligned(32))) uint16_t Filter_ADC1Raw[FILTER_DETECT_SAMPLE_SIZE] = {0};
__attribute__((aligned(32))) uint16_t Filter_ADC2Raw[FILTER_DETECT_SAMPLE_SIZE] = {0};
float Filter_ADC1Voltage[FILTER_DETECT_SAMPLE_SIZE] = {0.0f};
float Filter_ADC2Voltage[FILTER_DETECT_SAMPLE_SIZE] = {0.0f};

/* 各扫频点同步检波得到的输入、输出复数相量。 */
float Filter_InputReal[FILTER_SWEEP_POINT_COUNT] = {0.0f};
float Filter_InputImag[FILTER_SWEEP_POINT_COUNT] = {0.0f};
float Filter_OutputReal[FILTER_SWEEP_POINT_COUNT] = {0.0f};
float Filter_OutputImag[FILTER_SWEEP_POINT_COUNT] = {0.0f};

/* 各扫频点的输入峰峰值、输出峰峰值及线性幅值比。 */
float Filter_InputVpp[FILTER_SWEEP_POINT_COUNT] = {0.0f};
float Filter_OutputVpp[FILTER_SWEEP_POINT_COUNT] = {0.0f};
float Filter_Gain[FILTER_SWEEP_POINT_COUNT] = {0.0f};

/* 每个频点由输出相量除以输入相量得到的复数传递函数。 */
float Filter_TransferReal[FILTER_SWEEP_POINT_COUNT] = {0.0f};
float Filter_TransferImag[FILTER_SWEEP_POINT_COUNT] = {0.0f};
uint8_t Filter_TransferValid[FILTER_SWEEP_POINT_COUNT] = {0U};

/* 全频段连续域拟合模型，以及双线性变换后的实时二阶IIR模型。 */
FilterTransferModel_t Filter_TransferModel = {0};
FilterIIRModel_t Filter_IIRModel = {0};


/*
FFT_Complex用于备份FFT后的复数，用于计算相位
*/
void Math_FFT(uint16_t *ADC_Buff, float *FFT_IN,  float *FFT_OUT,float *FFT_Complex, uint16_t Sample_Size)
{
	for (uint16_t i = 0; i < Sample_Size; i ++)
	  {    
		  FFT_Complex[i] = ADC_Buff[i];
		  FFT_IN[i * 2] = ADC_Buff[i]/ 65535.f * 3.3f;
//		  printf("%f\r\n", FFT_IN[i * 2]);
		  FFT_IN[i * 2 + 1] = 0;
	  }
	  
	  arm_cfft_f32(&cfft_handler, FFT_IN, 0, 1);	
	  arm_cmplx_mag_f32(FFT_IN, FFT_OUT, Sample_Size / 2);
}


void Math_BubbleSort(float *Buff, uint16_t Size)
{
	float temp;
    for (int i = 0; i < Size - 1; i++) {
        for (int j = 0; j < Size - 1 - i; j++) {
            if (Buff[j] < Buff[j + 1]) { 
                temp = Buff[j];
                Buff[j] = Buff[j + 1];
                Buff[j + 1] = temp;
            }
        }
    }
}




SignalPara_t Math_CaculatePhase(float *FeedbackSignalAmp, float *FeedbackFFT_INPlural, uint16_t Sample_Size)//第二个数组为复数数组
{
	float MaxAmp = 0.0f;
	uint16_t MaxIndex = 0;
	
	SignalPara_t p = {0};
	
	for (uint16_t i = 1; i < Sample_Size / 2; i ++)
	{
		if (FeedbackSignalAmp[i] > MaxAmp)
		{
			MaxAmp = FeedbackSignalAmp[i];
			MaxIndex = i;
		}
	}
	
	p.Freq = 512000 / 512 * MaxIndex;
	float Real = FeedbackFFT_INPlural[2 * MaxIndex];
    float Imag = FeedbackFFT_INPlural[2 * MaxIndex + 1];
	p.Phase = atan2f(Imag, Real) * 180.0f / PI;
//	if (Phase < 180.0f) Phase += 180;
	return p;
}


void Math_FindMaxAndSecondMaxFreqAndAmp(float *FFT_OUT, SignalPara_t *pFirst, SignalPara_t *pSecond, uint16_t Sample_Size)
{
	pFirst->Amp = 0.0f;
	pFirst->Index = 0;
	pSecond->Amp = 0.0f;
	pSecond->Index = 0;
	
	for (uint16_t i = 1; i < (Sample_Size / 2); i ++)		//提取两个基波频率和幅度
	{
		if (FFT_OUT[i] > pFirst->Amp)
		{
			pSecond->Amp = pFirst->Amp;
			pSecond->Index = pFirst->Index;
			  
			pFirst->Amp = FFT_OUT[i];
			pFirst->Index = i;
		}
		else if (FFT_OUT[i] > pSecond->Amp)
		{
			pSecond->Amp = FFT_OUT[i];
		    pSecond->Index = i;
		}
	}
	
	pFirst->Freq = 1024000 * pFirst->Index / Sample_Size ;		//计算频率
	pSecond->Freq = 1024000 * pSecond->Index / Sample_Size ;
	
	if (pFirst->Freq < pSecond->Freq)	//始终设置First为较大的频率值
	{
		uint32_t Temp1, Temp2;
		float Temp3;
		
		Temp1 = pFirst->Freq;
		pFirst->Freq = pSecond->Freq;
		pSecond->Freq = Temp1;
		
		Temp2 = pFirst->Index;
		pFirst->Index = pSecond->Index;
		pSecond->Index = Temp2;
		
		Temp3 = pFirst->Amp;
		pFirst->Amp = pSecond->Amp;
		pSecond->Amp = Temp3;
	}
}

SignalPara_t Math_Get3rdHarmonicPara(float *FFT_OUT, SignalPara_t *p, uint16_t Sample_Size)
{
	SignalPara_t Harmonic3rd = {0};
	
	Harmonic3rd.Freq = 3 * p->Freq;
	Harmonic3rd.Index = Harmonic3rd.Freq * Sample_Size / 1024000;
	
	if (Harmonic3rd.Index <= Sample_Size / 2){
		Harmonic3rd.Amp = FFT_OUT[Harmonic3rd.Index];
	}
	else{
		Harmonic3rd.Amp = 0;
	}
	
	return Harmonic3rd;
}

SignalPara_t Math_Get5thHarmonicPara(float *FFT_OUT, SignalPara_t *p, uint16_t Sample_Size)
{
	SignalPara_t Harmonic5th = {0};
	
	Harmonic5th.Freq = 5 * p->Freq;
	Harmonic5th.Index = Harmonic5th.Freq * Sample_Size / 1024000;
	if (Harmonic5th.Index <= Sample_Size / 2){
		Harmonic5th.Amp = FFT_OUT[Harmonic5th.Index];
	}
	else{
		Harmonic5th.Amp = 0;
	}
	
	return Harmonic5th;
}

SignalRatio_t Math_CaculateRatio(SignalPara_t *Signal, SignalPara_t *Harmonic3rd, SignalPara_t *Harmonic5th)
{
	SignalRatio_t WaveRatio = {0};
	
	WaveRatio.Ratio3rd = Harmonic3rd->Amp / Signal->Amp;
	WaveRatio.Ratio5th = Harmonic5th->Amp / Signal->Amp;
	
	return WaveRatio;
}

float Math_LowPassFilter(float Last_val, float Curr_val)
{
	return (1.0 - Alpha) * Last_val + Alpha * Curr_val;
}

WaveformType_t Math_WaveformJudegeSecond(SignalPara_t *FirstSignal, SignalRatio_t *FirstRatio, SignalPara_t *SecondSignal, SignalRatio_t *SecondRatio)
{
	if ((FirstSignal->Freq != SecondSignal->Freq * 3) && (FirstSignal->Freq != SecondSignal->Freq * 5))
	{
		if ((SecondRatio->Ratio3rd > Threshold11) && (SecondRatio->Ratio3rd < Threshold12)){
			return Sine;
		}
		else{
			return Triangle;
		}
	}
	else if (FirstSignal->Freq == SecondSignal->Freq * 3)
	{
		if ((SecondRatio->Ratio5th > Threshold21) && (SecondRatio->Ratio5th < Threshold22)){
			return Sine;
		}
		else{
			return Triangle;
		}
	}
	else if (FirstSignal->Freq == SecondSignal->Freq * 5)
	{
		if ((SecondRatio->Ratio3rd > Threshold31) && (SecondRatio->Ratio3rd < Threshold32)){
			return Sine;
		}
		else{
			return Triangle;
		}
	}
	else
	{
		return 1;
	}
}

WaveformType_t Math_Math_WaveformJudegeFirst(SignalRatio_t *FirstRatio)
{
	if (FirstRatio->Ratio3rd < Threshold4){
		return Sine;
	}
	else{
		return Triangle;
	}
}

void Math_PreFFT(uint16_t *ADC_Buff, float *FFT_IN, uint16_t Sample_Size)	//注意ADC分辨率
{
	for (uint16_t i = 0; i < Sample_Size; i ++)
	{
		FFT_IN[i * 2] = ADC_Buff[i] / 65535.0f * 3.3f;
		FFT_IN[i * 2 + 1] = 0.0f;
	}
}

float Math_GetFreqAmp(float *FFT_OUT, uint16_t Sample_Size)
{
	uint16_t HalfSize = Sample_Size / 2;
	uint16_t MaxIndex = 0;
	float MaxAmp = 0.0f;

	for (uint16_t i = 1; i < HalfSize; i ++)
	{
		if (FFT_OUT[i] > MaxAmp)
		{
			MaxAmp = FFT_OUT[i];
			MaxIndex = i;
		}
	}

//	return 1024000 * MaxIndex / Sample_Size ;
	return 2.0f * MaxAmp / (float)Sample_Size;
}

/*
 * @brief  从ADC2 DMA交错缓冲区中分离两路通道数据，整理为FFT复数输入格式
 *         Mix_Buff布局: [CH6_0, CH7_0, CH6_1, CH7_1, ... CH6_511, CH7_511]
 *         每路各512点，分别存入复数数组(实部/虚部交错，虚部填0)
 *
 * @param  Mix_Buff          ADC2 DMA原始交错缓冲区，长度 Sample_Size(1024)
 * @param  FeedbackFFT_INFirst   CH6输出复数数组，长度 Sample_Size(1024) = 512点 × 2
 * @param  FeedbackFFT_INSecond  CH7输出复数数组，长度 Sample_Size(1024) = 512点 × 2
 * @param  Sample_Size       DMA总采样点数(两路合计，本工程为1024)
 */
void Math_Feedback_SeparateChannel(uint16_t *Mix_Buff, float *FeedbackFFT_INFirst,
                                   float *FeedbackFFT_INSecond, uint16_t Sample_Size)
{
    uint16_t HalfSize = Sample_Size / 2;    // 每路实际点数 = 512

    for (uint16_t i = 0; i < HalfSize; i ++)
    {
        // CH6(Rank1): Mix_Buff偶数索引
        FeedbackFFT_INFirst[i * 2]= (float)Mix_Buff[i * 2] / 65535.f * 3.3f;
        FeedbackFFT_INFirst[i * 2 + 1] = 0.0f;

        // CH7(Rank2): Mix_Buff奇数索引
        FeedbackFFT_INSecond[i * 2]= (float)Mix_Buff[i * 2 + 1] / 65535.f * 3.3f;
        FeedbackFFT_INSecond[i * 2 + 1] = 0.0f;
		
//		printf("%f,%f\r\n", FeedbackFFT_INFirst[i * 2], FeedbackFFT_INSecond[i * 2]);
    }
}


/*
 * @brief  对单路反馈信号做FFT并提取基波的频率、幅值和相位
 *         注意：FFT_IN数组会被arm_cfft_f32原地覆盖，调用后不可再还原原始时域数据
 *         FFT点数固定为 Sample_Size/2 = 512，使用已初始化的 cfft_handler_512
 *         等效采样率 Fs = APB1_CLK / (TIM4_Period + 1) / NbrOfConversion
 *                       = 120MHz / 2 / 117 / 2 ≈ 256410 Hz (每路)
 *
 * @param  pSignal       输出，填充Freq/Amp/Phase/Index
 * @param  FFT_IN        复数输入数组，长度 Sample_Size(1024)，函数内原地FFT
 * @param  FFT_OUT       幅值输出数组，长度 Sample_Size/2(512)
 * @param  Sample_Size   DMA总点数(1024)，函数内自动取半作为FFT点数
 */
void Math_Feedback_FFTAndExtractPhase(SignalPara_t *pSignal, float *FFT_IN,
                                      float *FFT_OUT, uint16_t Sample_Size)
{
    uint16_t HalfSize  = Sample_Size / 2;    // FFT实际点数 = 512
    uint16_t MaxIndex  = 0;
    float    MaxAmp    = 0.0f;

    // 1. 原地FFT，结果覆盖FFT_IN(复数)
    arm_cfft_f32(&cfft_handler_512, FFT_IN, 0, 1);

    // 2. 计算各频点幅值，存入FFT_OUT
    arm_cmplx_mag_f32(FFT_IN, FFT_OUT, HalfSize / 2);

//	for (uint16_t i = 1; i < HalfSize / 2; i ++)
//	{
//		printf("%f\r\n", FFT_OUT[i]);
//	}
	
    // 3. 寻找基波（跳过i=0直流分量，只看前半段）
    for (uint16_t i = 1; i < HalfSize / 2; i ++)
    {
        if (FFT_OUT[i] > MaxAmp)
        {
            MaxAmp= FFT_OUT[i];
            MaxIndex  = i;
        }
    }

    pSignal->Amp   = MaxAmp;
    pSignal->Index = MaxIndex;

    // 4. 计算频率
    // 每路等效Fs = TIM4触发频率 / NbrOfConversion
    pSignal->Freq = 512000 * MaxIndex / HalfSize;

    // 5. 从FFT原地复数结果中取对应频点的实部/虚部计算相位
    //    arm_cfft_f32执行后 FFT_IN[2*k]=实部, FFT_IN[2*k+1]=虚部
    float Real   = FFT_IN[2 * MaxIndex];
    float Imag   = FFT_IN[2 * MaxIndex + 1];
    pSignal->Phase = atan2f(Imag, Real) * 180.0f / PI;    // 单位:度, 范围[-180, 180]
}










/* 滤波器学习阶段的软件参数。 */
#define FILTER_ADC_WAIT_TIMEOUT_MS     50U   /* 1000点在1 MHz下仅需1 ms，50 ms用于异常超时保护。 */
#define FILTER_FPGA_2VPP_PERMILLE      858U  /* 幅值标定：1 Vpp约429‰，2 Vpp约858‰。 */
#define FILTER_CLASS_EDGE_POINTS       20U   /* 低、高频端分别取20个点求平均增益。 */
#define FILTER_CLASS_FEATURE_RATIO     1.8f  /* 中间峰值或谷值相对两端至少突出1.8倍。 */
#define FILTER_CLASS_END_RATIO         1.5f  /* 两端平均增益相差1.5倍时判断低通或高通。 */
#define FILTER_TWO_PI                  6.28318530717958647692f
#define FILTER_MODEL_REFERENCE_HZ      10000.0f /* 归一化参考频率，避免最小二乘矩阵数量级过大。 */
#define FILTER_MODEL_MIN_POINTS        20U      /* 少于20个有效频点时不进行模型拟合。 */
#define FILTER_TRANSFER_MIN_INPUT_SQ   1.0e-10f /* 输入复数幅值平方下限，防止复数除法放大噪声。 */

/*
 * @brief  从完整幅值曲线中初步判断低通、高通、带通或带阻。
 * @note   本阶段只按曲线形状判型，不进行未知电路传递函数拟合。
 */
static FilterType_t Math_ClassifyFilterByGain(void)
{
	uint16_t i;
	double lowSum = 0.0;
	double highSum = 0.0;
	float lowGain;
	float highGain;
	float interiorMax = 0.0f;
	float interiorMin = 1.0e30f;
	float peakRatio;
	float notchRatio;

	/* 低频端和高频端使用多点平均，降低单点噪声对判型结果的影响。 */
	for (i = 0U; i < FILTER_CLASS_EDGE_POINTS; i++)
	{
		lowSum += Filter_Gain[i];
		highSum += Filter_Gain[FILTER_SWEEP_POINT_COUNT - 1U - i];
	}
	lowGain = (float)(lowSum / (double)FILTER_CLASS_EDGE_POINTS);
	highGain = (float)(highSum / (double)FILTER_CLASS_EDGE_POINTS);

	/* 排除两端平均区间，在中间频段寻找带通峰值或带阻谷值。 */
	for (i = FILTER_CLASS_EDGE_POINTS;
	     i < (FILTER_SWEEP_POINT_COUNT - FILTER_CLASS_EDGE_POINTS);
	     i++)
	{
		if (Filter_Gain[i] > interiorMax)
		{
			interiorMax = Filter_Gain[i];
		}
		if (Filter_Gain[i] < interiorMin)
		{
			interiorMin = Filter_Gain[i];
		}
	}

	peakRatio = interiorMax / fmaxf(fmaxf(lowGain, highGain), 1.0e-6f);
	notchRatio = fminf(lowGain, highGain) / fmaxf(interiorMin, 1.0e-6f);

	/* 带通、带阻具有内部峰谷，优先于只比较曲线两端的低通、高通。 */
	if ((peakRatio >= FILTER_CLASS_FEATURE_RATIO) && (peakRatio >= notchRatio))
	{
		return Filter_BandPass;
	}
	if (notchRatio >= FILTER_CLASS_FEATURE_RATIO)
	{
		return Filter_BandStop;
	}
	if (lowGain >= highGain * FILTER_CLASS_END_RATIO)
	{
		return Filter_LowPass;
	}
	if (highGain >= lowGain * FILTER_CLASS_END_RATIO)
	{
		return Filter_HighPass;
	}

	return Filter_Unknown;
}



/*
 * @brief  将一个ADC原始采样数组的平均码值换算为平均电压。
 * @note   ADC2每个频点都调用该函数，以当前采样块平均值作为输出直流偏置。
 */
static float Math_CalculateADCMeanVoltage(const uint16_t *ADCRaw)
{
	uint16_t i;
	double rawSum = 0.0;

	for (i = 0U; i < FILTER_DETECT_SAMPLE_SIZE; i++)
	{
		rawSum += ADCRaw[i];
	}

	return (float)(rawSum / (double)FILTER_DETECT_SAMPLE_SIZE) *
	       FILTER_ADC_REFERENCE_V / FILTER_ADC_FULL_SCALE;
}
FilterType_t Math_JudegeFilter(void)
{
	uint16_t sweepIndex;
	FilterType_t filterType = Filter_Unknown;

	/* 清空上一次学习结果，避免扫描中途失败后误用旧数据。 */
	memset(Filter_InputReal, 0, sizeof(Filter_InputReal));
	memset(Filter_InputImag, 0, sizeof(Filter_InputImag));
	memset(Filter_OutputReal, 0, sizeof(Filter_OutputReal));
	memset(Filter_OutputImag, 0, sizeof(Filter_OutputImag));
	memset(Filter_InputVpp, 0, sizeof(Filter_InputVpp));
	memset(Filter_OutputVpp, 0, sizeof(Filter_OutputVpp));
	memset(Filter_Gain, 0, sizeof(Filter_Gain));
	memset(Filter_TransferReal, 0, sizeof(Filter_TransferReal));
	memset(Filter_TransferImag, 0, sizeof(Filter_TransferImag));
	memset(Filter_TransferValid, 0, sizeof(Filter_TransferValid));
	memset(&Filter_TransferModel, 0, sizeof(Filter_TransferModel));
	memset(&Filter_IIRModel, 0, sizeof(Filter_IIRModel));

	/* 整次扫频固定FPGA输出约为2 Vpp，等待幅值控制稳定后再改变频率。 */
	FPGA_Set_AmpPermille(FILTER_FPGA_2VPP_PERMILLE);
	HAL_Delay(10U);

	/* 扫频开始信息打印已关闭，只保留Command_Study中的增益曲线输出。 */
	// printf("FILTER_DETECT_START,Fs=1000000,N=%u,points=%u\r\n",
	// (unsigned int)FILTER_DETECT_SAMPLE_SIZE,
	// (unsigned int)FILTER_SWEEP_POINT_COUNT);

	for (sweepIndex = 0U; sweepIndex < FILTER_SWEEP_POINT_COUNT; sweepIndex++)
	{
		uint32_t frequencyHz = FILTER_SWEEP_START_HZ +
		                       (uint32_t)sweepIndex * FILTER_SWEEP_STEP_HZ;
		float outputDCOffsetV;

		FPGA_Send_FreqHz(frequencyHz);
		HAL_Delay(8);

		Math_StartADCSynchronousConversion();

		/* 原始ADC码转电压，再同步检波得到当前频点的复数实部和虚部。 */
		/* ADC2原始采样平均值换算为当前频点的输出直流偏置电压。 */
		outputDCOffsetV = Math_CalculateADCMeanVoltage(Filter_ADC2Raw);

		/* ADC1使用已知偏置，ADC2使用上面刚计算出的实测偏置。 */
		Math_ConvertADCToVoltage(Filter_ADC1Raw, FILTER_ADC1_BIAS_V);
		Math_ConvertADCToVoltage(Filter_ADC2Raw, outputDCOffsetV);
		Math_SynchronousDetection(frequencyHz, sweepIndex);
		Math_CalculateVpp(sweepIndex);
	}

	filterType = Math_ClassifyFilterByGain();

	/* 判型完成后计算全部复数H(jw)，再按该类型拟合连续模型并离散为1 MHz IIR。 */
	for (sweepIndex = 0U; sweepIndex < FILTER_SWEEP_POINT_COUNT; sweepIndex++)
	{
		(void)Math_CalculateTransferPoint(sweepIndex);
	}
	if (Math_FitTransferModel(filterType) != 0U)
	{
		(void)Math_DiscretizeTransferModel(FILTER_DETECT_SAMPLE_RATE_HZ);
	}
	FPGA_Send_FreqHz(FILTER_SWEEP_START_HZ);
	/* 扫频完成信息打印已关闭，只保留Command_Study中的增益曲线输出。 */
	// printf("FILTER_DETECT_DONE,points=%u,type=%u\r\n",
	// (unsigned int)FILTER_SWEEP_POINT_COUNT,
	// (unsigned int)filterType);

	return filterType;
}

/*
 * @brief  开启一次ADC1、ADC2同步DMA转换。
 * @note   调用前清除两路软件完成标志和TIM3计数值；
 *         当前为双规则同步且禁用数据打包，因此先启动ADC2从机DMA，再启动ADC1主机DMA。
 */
void Math_StartADCSynchronousConversion(void)
{
	/* 每次启动前先清除两路ADC转换完成标志位和TIM3计数值。 */
	adc1_done = 0U;
	adc2_done = 0U;
	__HAL_TIM_SET_COUNTER(&htim3, 0U);

	/* 双规则同步且两路独立DMA：先启动ADC2从机，再启动ADC1主机。 */
	HAL_ADCEx_MultiModeStart_DMA(&hadc2,
	                              (uint32_t *)Filter_ADC2Raw,
	                              FILTER_DETECT_SAMPLE_SIZE);
	HAL_ADCEx_MultiModeStart_DMA(&hadc1,
	                              (uint32_t *)Filter_ADC1Raw,
	                              FILTER_DETECT_SAMPLE_SIZE);
	HAL_TIM_Base_Start(&htim3);

	while ((adc1_done == 0U) || (adc2_done == 0U))
	{
	}

	HAL_TIM_Base_Stop(&htim3);
}

void Math_ConvertADCToVoltage(uint16_t *ADCRaw, float DCOffsetV)
{
	uint16_t i;
	float *adcVoltage;
	const float adcScale = FILTER_ADC_REFERENCE_V / FILTER_ADC_FULL_SCALE;

	/* 根据传入的原始数组选择对应的电压结果数组，函数接口只保留两个参数。 */
	if (ADCRaw == Filter_ADC1Raw)
	{
		adcVoltage = Filter_ADC1Voltage;
	}
	else if (ADCRaw == Filter_ADC2Raw)
	{
		adcVoltage = Filter_ADC2Voltage;
	}
	else
	{
		return;
	}

	/* 每个原始ADC码换算成电压后，减去调用者传入的直流偏置电压。 */
	for (i = 0U; i < FILTER_DETECT_SAMPLE_SIZE; i++)
	{
		adcVoltage[i] = (float)ADCRaw[i] * adcScale - DCOffsetV;
	}
}

/*
 * @brief  对一个频点的ADC1输入和ADC2输出进行复数同步检波。
 * @param  FrequencyHz 当前FPGA发波频率。
 * @param  SweepIndex  当前频点在扫频结果数组中的下标。
 *
 * 对去直流后的x[n]采用Hann窗同步检波：
 * Real = 2/sum(w) * sum(w[n] * x[n] * cos(theta[n]))
 * Imag = -2/sum(w) * sum(w[n] * x[n] * sin(theta[n]))
 * 因此Real+j*Imag表示该频率基波的复数峰值相量。
 */
void Math_SynchronousDetection(uint32_t FrequencyHz, uint16_t SweepIndex)
{
	uint16_t i;
	double inputRealSum = 0.0;
	double inputImagSum = 0.0;
	double outputRealSum = 0.0;
	double outputImagSum = 0.0;
	double windowSum = 0.0;
	double phaseStep = (double)FILTER_TWO_PI * (double)FrequencyHz /
	                   (double)FILTER_DETECT_SAMPLE_RATE_HZ;
	double windowStep = (double)FILTER_TWO_PI /
	                    (double)(FILTER_DETECT_SAMPLE_SIZE - 1U);
	double phaseSin = 0.0;
	double phaseCos = 1.0;
	double phaseStepSin = sin(phaseStep);
	double phaseStepCos = cos(phaseStep);
	double windowSin = 0.0;
	double windowCos = 1.0;
	double windowStepSin = sin(windowStep);
	double windowStepCos = cos(windowStep);

	if (SweepIndex >= FILTER_SWEEP_POINT_COUNT)
	{
		return;
	}


	/* 电压数组已经去除直流偏置，直接与同频正交参考信号相乘积分。 */
	for (i = 0U; i < FILTER_DETECT_SAMPLE_SIZE; i++)
	{
		double window = 0.5 - 0.5 * windowCos;
		double inputAC = (double)Filter_ADC1Voltage[i];
		double outputAC = (double)Filter_ADC2Voltage[i];
		double nextPhaseCos;
		double nextPhaseSin;
		double nextWindowCos;
		double nextWindowSin;

		inputRealSum += window * inputAC * phaseCos;
		inputImagSum -= window * inputAC * phaseSin;
		outputRealSum += window * outputAC * phaseCos;
		outputImagSum -= window * outputAC * phaseSin;
		windowSum += window;

		/* 复数旋转递推数字本振，避免在1000点循环内反复调用sin/cos。 */
		nextPhaseCos = phaseCos * phaseStepCos - phaseSin * phaseStepSin;
		nextPhaseSin = phaseSin * phaseStepCos + phaseCos * phaseStepSin;
		phaseCos = nextPhaseCos;
		phaseSin = nextPhaseSin;

		/* 使用相同的递推方法生成Hann窗。 */
		nextWindowCos = windowCos * windowStepCos - windowSin * windowStepSin;
		nextWindowSin = windowSin * windowStepCos + windowCos * windowStepSin;
		windowCos = nextWindowCos;
		windowSin = nextWindowSin;
	}

	if (windowSum > 1.0)
	{
		double scale = 2.0 / windowSum;
		Filter_InputReal[SweepIndex] = (float)(inputRealSum * scale);
		Filter_InputImag[SweepIndex] = (float)(inputImagSum * scale);
		Filter_OutputReal[SweepIndex] = (float)(outputRealSum * scale);
		Filter_OutputImag[SweepIndex] = (float)(outputImagSum * scale);
	}
}

/*
 * @brief  根据同步检波复数相量计算输入、输出峰峰值及线性幅值比。
 * @note   sqrt(Real^2+Imag^2)是正弦峰值，因此峰峰值需要再乘2。
 */
void Math_CalculateVpp(uint16_t SweepIndex)
{
	float inputPeak;
	float outputPeak;

	if (SweepIndex >= FILTER_SWEEP_POINT_COUNT)
	{
		return;
	}

	inputPeak = sqrtf(Filter_InputReal[SweepIndex] * Filter_InputReal[SweepIndex] +
	                  Filter_InputImag[SweepIndex] * Filter_InputImag[SweepIndex]);
	outputPeak = sqrtf(Filter_OutputReal[SweepIndex] * Filter_OutputReal[SweepIndex] +
	                   Filter_OutputImag[SweepIndex] * Filter_OutputImag[SweepIndex]);

	Filter_InputVpp[SweepIndex] = 2.0f * inputPeak;
	Filter_OutputVpp[SweepIndex] = 2.0f * outputPeak;

	if (Filter_InputVpp[SweepIndex] > 1.0e-6f)
	{
		Filter_Gain[SweepIndex] = Filter_OutputVpp[SweepIndex] /
		                          Filter_InputVpp[SweepIndex];
	}
	else
	{
		Filter_Gain[SweepIndex] = 0.0f;
	}
}
/*
 * 求解最多5阶的实数线性方程组，供传递函数最小二乘拟合内部使用。
 * 使用带部分选主元的Gauss-Jordan消元，避免额外的大型矩阵库依赖。
 */
static uint8_t Math_SolveLinearSystem(double Matrix[5][5],
                                      double Right[5],
                                      double Result[5],
                                      uint8_t Order)
{
	double augmented[5][6] = {{0.0}};
	uint8_t row;
	uint8_t column;
	uint8_t pivot;

	for (row = 0U; row < Order; row++)
	{
		for (column = 0U; column < Order; column++)
		{
			augmented[row][column] = Matrix[row][column];
		}
		augmented[row][Order] = Right[row];
	}

	for (column = 0U; column < Order; column++)
	{
		double pivotAbs = fabs(augmented[column][column]);
		pivot = column;

		/* 选择当前列绝对值最大的元素作为主元，提高数值稳定性。 */
		for (row = column + 1U; row < Order; row++)
		{
			double candidate = fabs(augmented[row][column]);
			if (candidate > pivotAbs)
			{
				pivotAbs = candidate;
				pivot = row;
			}
		}
		if (pivotAbs < 1.0e-18)
		{
			return 0U;
		}

		if (pivot != column)
		{
			for (uint8_t j = column; j <= Order; j++)
			{
				double temporary = augmented[column][j];
				augmented[column][j] = augmented[pivot][j];
				augmented[pivot][j] = temporary;
			}
		}

		/* 将主元归一化为1。 */
		{
			double divisor = augmented[column][column];
			for (uint8_t j = column; j <= Order; j++)
			{
				augmented[column][j] /= divisor;
			}
		}

		/* 消去其他行的当前列。 */
		for (row = 0U; row < Order; row++)
		{
			if (row != column)
			{
				double factor = augmented[row][column];
				for (uint8_t j = column; j <= Order; j++)
				{
					augmented[row][j] -= factor * augmented[column][j];
				}
			}
		}
	}

	for (row = 0U; row < Order; row++)
	{
		Result[row] = augmented[row][Order];
	}
	return 1U;
}

/*
 * @brief  计算一个扫频点的复数传递函数H(jw)=Y(jw)/X(jw)。
 * @param  SweepIndex 当前扫频点下标，范围0~3980。
 * @retval 1表示计算成功；0表示下标错误或输入相量过小。
 *
 * 复数除法：
 * Hr = (Yr*Xr + Yi*Xi) / (Xr^2 + Xi^2)
 * Hi = (Yi*Xr - Yr*Xi) / (Xr^2 + Xi^2)
 */
uint8_t Math_CalculateTransferPoint(uint16_t SweepIndex)
{
	float inputReal;
	float inputImag;
	float outputReal;
	float outputImag;
	float inputMagnitudeSquared;

	if (SweepIndex >= FILTER_SWEEP_POINT_COUNT)
	{
		return 0U;
	}

	inputReal = Filter_InputReal[SweepIndex];
	inputImag = Filter_InputImag[SweepIndex];
	outputReal = Filter_OutputReal[SweepIndex];
	outputImag = Filter_OutputImag[SweepIndex];
	inputMagnitudeSquared = inputReal * inputReal + inputImag * inputImag;

	Filter_TransferReal[SweepIndex] = 0.0f;
	Filter_TransferImag[SweepIndex] = 0.0f;
	Filter_TransferValid[SweepIndex] = 0U;

	if (inputMagnitudeSquared <= FILTER_TRANSFER_MIN_INPUT_SQ)
	{
		return 0U;
	}

	Filter_TransferReal[SweepIndex] =
		(outputReal * inputReal + outputImag * inputImag) /
		inputMagnitudeSquared;
	Filter_TransferImag[SweepIndex] =
		(outputImag * inputReal - outputReal * inputImag) /
		inputMagnitudeSquared;
	Filter_TransferValid[SweepIndex] = 1U;
	return 1U;
}

/*
 * @brief  根据所有有效H(jw)拟合二阶连续域传递函数。
 * @param  FilterType 已由幅值曲线判断出的滤波器类型。
 * @retval 1表示拟合成功；0表示有效点不足、矩阵奇异或分母不稳定。
 *
 * 先使用归一化变量p=s/wRef拟合：
 * H(p) = (b0 + b1*p + b2*p^2) / (1 + a1*p + a2*p^2)
 *
 * 根据类型减少分子未知量：低通只拟合b0，高通只拟合b2，
 * 带通只拟合b1，带阻只拟合b0和b2；分母a1、a2始终参与拟合。
 */
uint8_t Math_FitTransferModel(FilterType_t FilterType)
{
	/* 参数编号：0=b0，1=b1，2=b2，3=a1，4=a2。 */
	uint8_t active[5] = {0U, 1U, 2U, 3U, 4U};
	uint8_t activeCount = 5U;
	uint16_t validCount = 0U;
	uint16_t k;
	double normal[5][5] = {{0.0}};
	double right[5] = {0.0};
	double solved[5] = {0.0};
	double coefficient[5] = {0.0};
	double referenceRad = (double)FILTER_TWO_PI *
	                      (double)FILTER_MODEL_REFERENCE_HZ;
	double errorEnergy = 0.0;
	double responseEnergy = 0.0;

	memset(&Filter_TransferModel, 0, sizeof(Filter_TransferModel));
	Filter_TransferModel.Type = FilterType;
	Filter_TransferModel.ReferenceHz = FILTER_MODEL_REFERENCE_HZ;

	switch (FilterType)
	{
		case Filter_LowPass:
			active[0] = 0U; active[1] = 3U; active[2] = 4U;
			activeCount = 3U;
			break;
		case Filter_HighPass:
			active[0] = 2U; active[1] = 3U; active[2] = 4U;
			activeCount = 3U;
			break;
		case Filter_BandPass:
			active[0] = 1U; active[1] = 3U; active[2] = 4U;
			activeCount = 3U;
			break;
		case Filter_BandStop:
			active[0] = 0U; active[1] = 2U;
			active[2] = 3U; active[3] = 4U;
			activeCount = 4U;
			break;
		default:
			/* 类型未知时保留完整二阶分子，作为通用二阶模型拟合。 */
			break;
	}

	for (k = 0U; k < FILTER_SWEEP_POINT_COUNT; k++)
	{
		double columnReal[5];
		double columnImag[5];
		double frequencyHz;
		double omegaNormalized;
		double omegaSquared;
		double measuredReal;
		double measuredImag;
		double weight;
		uint8_t row;
		uint8_t column;

		if (Filter_TransferValid[k] == 0U)
		{
			continue;
		}

		frequencyHz = (double)FILTER_SWEEP_START_HZ +
		              (double)k * (double)FILTER_SWEEP_STEP_HZ;
		omegaNormalized = frequencyHz / (double)FILTER_MODEL_REFERENCE_HZ;
		omegaSquared = omegaNormalized * omegaNormalized;
		measuredReal = Filter_TransferReal[k];
		measuredImag = Filter_TransferImag[k];

		/*
		 * 线性化方程：B(p)-H(p)*a1*p-H(p)*a2*p^2=H(p)。
		 * p=j*omegaNormalized，以下是五个实系数对应的复数列。
		 */
		columnReal[0] = 1.0;                         columnImag[0] = 0.0;
		columnReal[1] = 0.0;                         columnImag[1] = omegaNormalized;
		columnReal[2] = -omegaSquared;               columnImag[2] = 0.0;
		columnReal[3] = measuredImag * omegaNormalized;
		columnImag[3] = -measuredReal * omegaNormalized;
		columnReal[4] = measuredReal * omegaSquared;
		columnImag[4] = measuredImag * omegaSquared;

		/* 50 Hz线性扫频在高频点更密集，1/f权重近似对数频率等权。 */
		weight = (double)FILTER_MODEL_REFERENCE_HZ / frequencyHz;

		for (row = 0U; row < activeCount; row++)
		{
			uint8_t fullRow = active[row];
			right[row] += weight *
			              (columnReal[fullRow] * measuredReal +
			               columnImag[fullRow] * measuredImag);

			for (column = 0U; column < activeCount; column++)
			{
				uint8_t fullColumn = active[column];
				normal[row][column] += weight *
					(columnReal[fullRow] * columnReal[fullColumn] +
					 columnImag[fullRow] * columnImag[fullColumn]);
			}
		}
		validCount++;
	}

	if (validCount < FILTER_MODEL_MIN_POINTS)
	{
		return 0U;
	}

	/* 给法方程对角线加入极小正则项，降低接近奇异时的数值敏感性。 */
	{
		double diagonalSum = 0.0;
		for (uint8_t i = 0U; i < activeCount; i++)
		{
			diagonalSum += fabs(normal[i][i]);
		}
		for (uint8_t i = 0U; i < activeCount; i++)
		{
			normal[i][i] += diagonalSum * 1.0e-12 + 1.0e-18;
		}
	}

	if (Math_SolveLinearSystem(normal, right, solved, activeCount) == 0U)
	{
		return 0U;
	}
	for (uint8_t i = 0U; i < activeCount; i++)
	{
		coefficient[active[i]] = solved[i];
	}

	/* 对二阶被动RLC模型，归一化分母1+a1*p+a2*p^2必须满足a1>0、a2>0。 */
	if ((coefficient[3] <= 0.0) || (coefficient[4] <= 0.0))
	{
		return 0U;
	}

	/* 将归一化p域系数还原为实际s域系数。 */
	Filter_TransferModel.Numerator[0] = coefficient[0];
	Filter_TransferModel.Numerator[1] = coefficient[1] / referenceRad;
	Filter_TransferModel.Numerator[2] = coefficient[2] /
	                                           (referenceRad * referenceRad);
	Filter_TransferModel.Denominator[0] = 1.0;
	Filter_TransferModel.Denominator[1] = coefficient[3] / referenceRad;
	Filter_TransferModel.Denominator[2] = coefficient[4] /
	                                             (referenceRad * referenceRad);

	/* 重新计算所有有效点的复数相对均方根误差，供调试和模型可信度判断。 */
	for (k = 0U; k < FILTER_SWEEP_POINT_COUNT; k++)
	{
		double frequencyHz;
		double omegaNormalized;
		double omegaSquared;
		double numeratorReal;
		double numeratorImag;
		double denominatorReal;
		double denominatorImag;
		double denominatorMagnitude;
		double fittedReal;
		double fittedImag;
		double measuredReal;
		double measuredImag;
		double errorReal;
		double errorImag;
		double weight;

		if (Filter_TransferValid[k] == 0U)
		{
			continue;
		}

		frequencyHz = (double)FILTER_SWEEP_START_HZ +
		              (double)k * (double)FILTER_SWEEP_STEP_HZ;
		omegaNormalized = frequencyHz / (double)FILTER_MODEL_REFERENCE_HZ;
		omegaSquared = omegaNormalized * omegaNormalized;
		numeratorReal = coefficient[0] - coefficient[2] * omegaSquared;
		numeratorImag = coefficient[1] * omegaNormalized;
		denominatorReal = 1.0 - coefficient[4] * omegaSquared;
		denominatorImag = coefficient[3] * omegaNormalized;
		denominatorMagnitude = denominatorReal * denominatorReal +
		                       denominatorImag * denominatorImag;
		if (denominatorMagnitude <= 1.0e-24)
		{
			continue;
		}

		fittedReal = (numeratorReal * denominatorReal +
		              numeratorImag * denominatorImag) / denominatorMagnitude;
		fittedImag = (numeratorImag * denominatorReal -
		              numeratorReal * denominatorImag) / denominatorMagnitude;
		measuredReal = Filter_TransferReal[k];
		measuredImag = Filter_TransferImag[k];
		errorReal = measuredReal - fittedReal;
		errorImag = measuredImag - fittedImag;
		weight = (double)FILTER_MODEL_REFERENCE_HZ / frequencyHz;
		errorEnergy += weight *
		               (errorReal * errorReal + errorImag * errorImag);
		responseEnergy += weight *
		                  (measuredReal * measuredReal + measuredImag * measuredImag);
	}

	if (responseEnergy <= 1.0e-24)
	{
		return 0U;
	}
	Filter_TransferModel.RelativeError =
		(float)sqrt(errorEnergy / responseEnergy);
	Filter_TransferModel.Valid = 1U;
	return 1U;
}

/*
 * @brief  将已拟合的连续二阶传递函数通过双线性变换离散为二阶IIR。
 * @param  SampleRateHz 实时采集和数字滤波使用的采样率，当前可传1 MHz。
 * @retval 1表示离散化成功；0表示连续模型无效或系数不稳定。
 *
 * 使用s=K*(1-z^-1)/(1+z^-1)。K默认是2*Fs，并在二阶固有频率处
 * 进行预畸变，使数字滤波器在主要转折/中心频率附近更接近模拟模型。
 */
uint8_t Math_DiscretizeTransferModel(float SampleRateHz)
{
	double b0;
	double b1;
	double b2;
	double a0;
	double a1;
	double a2;
	double characteristicRad;
	double transformK;
	double numerator0;
	double numerator1;
	double numerator2;
	double denominator0;
	double denominator1;
	double denominator2;

	memset(&Filter_IIRModel, 0, sizeof(Filter_IIRModel));
	if ((Filter_TransferModel.Valid == 0U) || (SampleRateHz <= 0.0f))
	{
		return 0U;
	}

	b0 = Filter_TransferModel.Numerator[0];
	b1 = Filter_TransferModel.Numerator[1];
	b2 = Filter_TransferModel.Numerator[2];
	a0 = Filter_TransferModel.Denominator[0];
	a1 = Filter_TransferModel.Denominator[1];
	a2 = Filter_TransferModel.Denominator[2];
	if ((a0 <= 0.0) || (a1 <= 0.0) || (a2 <= 0.0))
	{
		return 0U;
	}

	characteristicRad = sqrt(a0 / a2);
	transformK = 2.0 * (double)SampleRateHz;
	if ((characteristicRad > 0.0) &&
	    (characteristicRad < 0.95 * (double)PI * (double)SampleRateHz))
	{
		double tangent = tan(characteristicRad /
		                     (2.0 * (double)SampleRateHz));
		if (fabs(tangent) > 1.0e-12)
		{
			transformK = characteristicRad / tangent;
		}
	}

	/* 乘以(1+z^-1)^2后，展开分子和分母的z^-1系数。 */
	numerator0 = b0 + b1 * transformK + b2 * transformK * transformK;
	numerator1 = 2.0 * b0 - 2.0 * b2 * transformK * transformK;
	numerator2 = b0 - b1 * transformK + b2 * transformK * transformK;
	denominator0 = a0 + a1 * transformK + a2 * transformK * transformK;
	denominator1 = 2.0 * a0 - 2.0 * a2 * transformK * transformK;
	denominator2 = a0 - a1 * transformK + a2 * transformK * transformK;

	if (fabs(denominator0) <= 1.0e-24)
	{
		return 0U;
	}

	Filter_IIRModel.B0 = (float)(numerator0 / denominator0);
	Filter_IIRModel.B1 = (float)(numerator1 / denominator0);
	Filter_IIRModel.B2 = (float)(numerator2 / denominator0);
	Filter_IIRModel.A1 = (float)(denominator1 / denominator0);
	Filter_IIRModel.A2 = (float)(denominator2 / denominator0);
	Filter_IIRModel.SampleRateHz = SampleRateHz;
	Filter_IIRModel.PrewarpHz = (float)(characteristicRad /
	                                         (double)FILTER_TWO_PI);

	/* 二阶分母1+A1*z^-1+A2*z^-2的Jury稳定条件。 */
	if (((1.0f + Filter_IIRModel.A1 + Filter_IIRModel.A2) <= 0.0f) ||
	    ((1.0f - Filter_IIRModel.A1 + Filter_IIRModel.A2) <= 0.0f) ||
	    ((1.0f - Filter_IIRModel.A2) <= 0.0f))
	{
		memset(&Filter_IIRModel, 0, sizeof(Filter_IIRModel));
		return 0U;
	}

	/* X1/X2/Y1/Y2已由memset清零，可直接作为实时IIR的初始状态。 */
	Filter_IIRModel.Valid = 1U;
	return 1U;
}
