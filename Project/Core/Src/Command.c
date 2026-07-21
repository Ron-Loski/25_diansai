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
	if (strcmp(Line, "EmulateBypass") == 0)
	{
		Command = EmulateBypass;
	}
	if (strcmp(Line, "EmulateIIR") == 0)
	{
		Command = EmulateIIR;
	}
	if (strcmp(Line, "EmulateStop") == 0)
	{
		Command = EmulateStop;
	}
	if (strcmp(Line, "EmulateStatus") == 0)
	{
		Command = EmulateStatus;
	}
	if (strcmp(Line, "EmulateSpiTest50k") == 0)
	{
		Command = EmulateSpiTest50k;
	}
	if (strcmp(Line, "EmulateSpiTestDC") == 0)
	{
		Command = EmulateSpiTestDC;
	}
}



void Command_Execute(void)
{
	if (Command == EmulateBypass)
	{
		if (FilterEmulation_Start(FILTER_EMULATION_BYPASS) == HAL_OK)
			printf("EMULATE_STARTED,BYPASS,Fs=1250000\r\n");
		else
			printf("EMULATE_ERROR,BYPASS_START_FAILED\r\n");
		Command = 0;
	}
	if (Command == EmulateIIR)
	{
		if (FilterEmulation_Start(FILTER_EMULATION_IIR) == HAL_OK)
			printf("EMULATE_STARTED,IIR,Fs=1250000\r\n");
		else
			printf("EMULATE_ERROR,MODEL_INVALID_OR_START_FAILED\r\n");
		Command = 0;
	}
	if (Command == EmulateSpiTest50k)
	{
		if (FilterEmulation_Start(FILTER_EMULATION_SPI_TEST_50K) == HAL_OK)
			printf("EMULATE_STARTED,SPI_TEST_50K,Fs=1250000,Fout=50000\r\n");
		else
			printf("EMULATE_ERROR,SPI_TEST_50K_START_FAILED\r\n");
		Command = 0;
	}
	if (Command == EmulateSpiTestDC)
	{
		if (FilterEmulation_Start(FILTER_EMULATION_SPI_TEST_DC) == HAL_OK)
			printf("EMULATE_STARTED,SPI_TEST_DC,Fs=1250000,Vout=1.0\r\n");
		else
			printf("EMULATE_ERROR,SPI_TEST_DC_START_FAILED\r\n");
		Command = 0;
	}
	if (Command == EmulateStop)
	{
		FilterEmulation_Stop();
		printf("EMULATE_STOPPED\r\n");
		Command = 0;
	}
	if (Command == EmulateStatus)
	{
		FilterEmulation_PrintStatus();
		Command = 0;
	}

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
    if (Command != Study_Button)
    {
        return;
    }

	/* 先清除Study命令；学习期间新收到的EmulateStatus可在返回主循环后执行。 */
	Command = 0;
    FilterEmulation_Stop();
	printf("FILTER_STUDY_STARTED,start_hz=%u,end_hz=%u,step_hz=%u,points=%u\r\n",
	       (unsigned int)FILTER_SWEEP_START_HZ,
	       (unsigned int)FILTER_SWEEP_END_HZ,
	       (unsigned int)FILTER_SWEEP_STEP_HZ,
	       (unsigned int)FILTER_SWEEP_POINT_COUNT);
    FilterType = Math_JudegeFilter();

	if (Filter_LearningFailedFrequencyHz != 0U)
	{
		printf("FILTER_STUDY_FAILED,freq_hz=%lu,adc_error=%u,adc_timeouts=%lu\r\n",
		       (unsigned long)Filter_LearningFailedFrequencyHz,
		       (unsigned int)Filter_LearningLastAdcError,
		       (unsigned long)Filter_LearningAdcTimeoutCount);
	}
	else
	{
		printf("FILTER_STUDY_DONE,type=%u,model_valid=%u,lm_budget_hit=%u,fit_error=%f\r\n",
		       (unsigned int)FilterType,
		       (unsigned int)Filter_TransferModel.Valid,
		       (unsigned int)Filter_LearningLmBudgetHit,
		       (double)Filter_TransferModel.RelativeError);
	}
}
