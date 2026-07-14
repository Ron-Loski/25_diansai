#include "Command.h"

void Command_Judege(char *Line)
{
	if (strcmp(Line, "Freq5Plus") == 0)
	{
		Command = Freq5Plus;
	}
	if (strcmp(Line, "Freq5Minus") == 0)
	{
		Command = Freq5Minus;
	}
	if (strcmp(Line, "Freq10Plus") == 0)
	{
		Command = Freq10Plus;
	}
	if (strcmp(Line, "Freq10Minus") == 0)
	{
		Command = Freq10Minus;
	}
	if (strcmp(Line, "Freq100Plus") == 0)
	{
		Command = Freq100Plus;
	}
	if (strcmp(Line, "Freq100Minus") == 0)
	{
		Command = Freq100Minus;
	}
	if (strcmp(Line, "Freq200Plus") == 0)
	{
		Command = Freq200Plus;
	}
	if (strcmp(Line, "Freq200Minus") == 0)
	{
		Command = Freq200Minus;
	}
	if (strcmp(Line, "Freq1000Plus") == 0)
	{
		Command = Freq1000Plus;
	}
	if (strcmp(Line, "Freq1000Minus") == 0)
	{
		Command = Freq1000Minus;
	}
	if (strcmp(Line, "Freq50000Plus") == 0)
	{
		Command = Freq50000Plus;
	}
	if (strcmp(Line, "Freq50000Minus") == 0)
	{
		Command = Freq50000Minus;
	}
	if (strcmp(Line, "AmpPlus") == 0)
	{
		Command = AmpPlus;
	}
	if (strcmp(Line, "AmpMinus") == 0)
	{
		Command = AmpMinus;
	}
	if (strcmp(Line, "AmpPlus1") == 0)
	{
		Command = AmpPlus1;
	}
	if (strcmp(Line, "AmpMinus1") == 0)
	{
		Command = AmpMinus1;
	}
	if (strcmp(Line, "Base3") == 0)
	{
		Command = Base3;
	}
	if (strcmp(Line, "Base4_StepPlus") == 0)
	{
		Command = Base4_StepPlus;
	}
	if (strcmp(Line, "Base4_StepMinus") == 0)
	{
		Command = Base4_StepMinus;
	}
	if (strcmp(Line, "Study_Button") == 0)
	{
		Command = Study_Button;
	}
	if (strcmp(Line, "WaveSine") == 0)
	{
		Command = WaveSine;
	}
	if (strcmp(Line, "WaveTriangle") == 0)
	{
		Command = WaveTriangle;
	}
	if (strcmp(Line, "WaveRectangle") == 0)
	{
		Command = WaveRectangle;
	}
	if (strcmp(Line, "DutyPlus") == 0)
	{
		Command = DutyPlus;
	}
	if (strcmp(Line, "DutyMinus") == 0)
	{
		Command = DutyMinus;
	}
}



void Command_Execute(void)
{
	if (Command == Freq5Plus){
		  FPGA_Freq += 5;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == Freq5Minus){
		  FPGA_Freq -= 5;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	  
		  
		  Command = 0;
	} 
	
	if (Command == Freq10Plus){
		  FPGA_Freq += 10;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == Freq10Minus){
		  FPGA_Freq -= 10;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	  
		  
		  Command = 0;
	}  
	if (Command == Freq100Plus){
		  FPGA_Freq += 100;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == Freq100Minus){
		  FPGA_Freq -= 100;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	  
		  
		  Command = 0;
	  }
	  if (Command == Freq200Plus){
		  FPGA_Freq += 200;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == Freq200Minus){
		  FPGA_Freq -= 200;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == Freq1000Plus){
		  FPGA_Freq += 1000;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == Freq1000Minus){
		  FPGA_Freq -= 1000;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == Freq50000Plus){
		  FPGA_Freq += 50000;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == Freq50000Minus){
		  FPGA_Freq -= 50000;
		  if (FPGA_Freq <1000){
			  hz(FPGA_Freq);
		  }
		  else if (FPGA_Freq < 1000000){
			  khz(FPGA_Freq / 1000.0f);
		  }
		  else if (FPGA_Freq >= 1000000){
			  mhz(FPGA_Freq / 1000000.0f);
		  }	 
		  
		  Command = 0;
	  }
	  if (Command == AmpPlus){
		  FPGA_AMP += AMP_Step;
		  AMP_Volatge += 0.1f;
		  FPGA_Set_AmpPermille(FPGA_AMP);
		  Command = 0;
	  }
	  if (Command == AmpMinus){
		  FPGA_AMP -= AMP_Step;
		  AMP_Volatge -= 0.1f;
		  FPGA_Set_AmpPermille(FPGA_AMP);
		  Command = 0;
	  }
	  
	  
	  if (Command == AmpPlus1){
		  FPGA_AMP += AMP_Step1;
		  AMP_Volatge += 0.1f;
		  FPGA_Set_AmpPermille(FPGA_AMP);
		  Command = 0;
	  }
	  if (Command == AmpMinus1){
		  FPGA_AMP -= AMP_Step1;
		  AMP_Volatge -= 0.1f;
		  FPGA_Set_AmpPermille(FPGA_AMP);
		  Command = 0;
	  }
	  if (Command == WaveSine){
		  FPGA_Set_Waveform(FPGA_WAVE_SINE);
		  Command = 0;
	  }
	  if (Command == WaveTriangle){
		  FPGA_Set_Waveform(FPGA_WAVE_TRIANGLE);
		  Command = 0;
	  }
	  if (Command == WaveRectangle){
		  FPGA_Set_Waveform(FPGA_WAVE_RECTANGLE);
		  Command = 0;
	  }
	  if (Command == DutyPlus){
		  if (FPGA_DutyPercent < 50U)
		  {
			  FPGA_Set_DutyPercent((uint8_t)(FPGA_DutyPercent + 5U));
		  }
		  Command = 0;
	  }
	  if (Command == DutyMinus){
		  if (FPGA_DutyPercent > 10U)
		  {
			  FPGA_Set_DutyPercent((uint8_t)(FPGA_DutyPercent - 5U));
		  }
		  Command = 0;
	  }
}

void Command_Base_3(void)
{
	if (Command == Base3)
	{
		khz(1);
		FPGA_Set_AmpPermille(162);
	}
	
	Command = 0;
}

float32_t Base4_VoltageStep = 0.9f;

void Command_Base_4(void)
{
	if (Command == Base4_StepMinus){
		Base4_VoltageStep += 0.1f;
		
		if (Base4_VoltageStep == 1.0f){
			hz(2350);
		}else if (Base4_VoltageStep == 1.1f){
			hz(2310);
		}else if (Base4_VoltageStep == 1.2f){
			hz(2150);
		}else if (Base4_VoltageStep == 1.3f){
			hz(2000);
		}else if (Base4_VoltageStep == 1.4f){
			hz(1860);
		}else if (Base4_VoltageStep == 1.5f){
			hz(1740);
		}else if (Base4_VoltageStep == 1.6f){
			hz(1650);
		}else if (Base4_VoltageStep == 1.7f){
			hz(1540);
		}else if (Base4_VoltageStep == 1.8f){
			hz(1450);
		}else if (Base4_VoltageStep == 1.9f){
			hz(1350);
		}else if (Base4_VoltageStep == 2.0f){
			hz(1285);
		}
		
		Command = 0;
	}
}

void Command_Study(void)
{
	if (Command == Study_Button)
	{
		uint16_t i;

		FilterType = Math_JudegeFilter();

		/* 增益曲线打印暂时关闭。 */
//		 for (i = 0U; i < FILTER_SWEEP_POINT_COUNT; i++)
//		 {
//		 	uint32_t frequencyHz = FILTER_SWEEP_START_HZ +
//		 	                       (uint32_t)i * FILTER_SWEEP_STEP_HZ;
//		 	printf("%lu,%f\r\n",
//		 	       (unsigned long)frequencyHz,
//		 	       (double)Filter_Gain[i]);
//		 }

		/*
		 * 打印扫频最后一个频点的两路ADC原始采样数据。
		 * 每行格式：ADC1输入原始码,ADC2输出原始码。
		 */
		for (i = 0U; i < FILTER_DETECT_SAMPLE_SIZE; i++)
		{
			printf("%u,%u\r\n",
			       (unsigned int)Filter_ADC1Raw[i],
			       (unsigned int)Filter_ADC2Raw[i]);
		}
	}
	
	Command = 0;
}
