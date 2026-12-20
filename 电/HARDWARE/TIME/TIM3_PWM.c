#include "TIM3_PWM.h"
#include "MOTOR.h"


/**** TIM3 Configure timer channel1, 2outputPWMsquare wave ***

*** Function: motor speed control ***

*** PWMFrequency:5KHz ***

*** Change duty cycle via TIM_SetComparex(TIMx,xxx); ***

*** Interface:
					 STM32F      L298Nmotor driver
					PA6--ENA       PA7--ENB   



*/
void TIM3_PWM_Init(u16 arr,u16 psc)
{  
	GPIO_InitTypeDef GPIO_InitStructure;
	TIM_TimeBaseInitTypeDef  TIM_TimeBaseStructure;
	TIM_OCInitTypeDef  TIM_OCInitStructure;
	
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);	//Enable timer3clock
 	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);  //EnableGPIOperipheral
	
	//GPIO_PinRemapConfig(GPIO_PartialRemap_TIM3, ENABLE); //Timer3partial remap  TIM3_CH2->PB5    
 
   //Init outputTIM3two channelsPWMPWM waveform pin(CH1->PA6 CH2->PA7)
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6|GPIO_Pin_7; //TIM3_CH1, CH2
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;  //AF push-pull
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);//InitGPIO
 
   //InitTIM3
	TIM_TimeBaseStructure.TIM_Period = arr; //Auto-reload period loaded at next update event
	TIM_TimeBaseStructure.TIM_Prescaler =psc; //Prescaler value dividing the TIMxclock frequency 
	TIM_TimeBaseStructure.TIM_ClockDivision = 0; //Set clock division:TDTS = Tck_tim
	TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;  //TIMUp-count mode
	TIM_TimeBaseInit(TIM3, &TIM_TimeBaseStructure); //byTIM_TimeBaseInitStructInit with params in TIMx time base unit
	
	//InitTIM3 Channe12 PWMmode	 
	TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1; //Select timer mode:TIMPWM mode1
 	TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable; //Compare output enable
	TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High; //Output polarity:TIMOutput compare polarity high
	
	TIM_OC1Init(TIM3, &TIM_OCInitStructure);  //Init peripheral with specified paramsTIM3 OC1
  TIM_OC2Init(TIM3, &TIM_OCInitStructure);  //Init peripheral with specified paramsTIM3 OC2
	
	TIM_OC1PreloadConfig(TIM3, TIM_OCPreload_Enable);  //EnableTIM3atCCR1 preload register on
  TIM_OC2PreloadConfig(TIM3, TIM_OCPreload_Enable);
	
	TIM_Cmd(TIM3, ENABLE);  //EnableTIM3
}

