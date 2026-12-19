#include "Servo.h"
#include "Delay.h"

/*
*** TIM2  Configure timer2PWMControlSG90servo ***

*** PWMFrequency:50Hz ***

*** Interface:PA0->servo1 ***



*/
void myServo_Init(u16 arr,u16 psc)
{  
	GPIO_InitTypeDef GPIO_InitStructure;
	TIM_TimeBaseInitTypeDef  TIM_TimeBaseStructure;
	TIM_OCInitTypeDef  TIM_OCInitStructure;
	
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);	//Enable timer2clock
 	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);  //EnableGPIOperipheral
	
 
   //Init outputTIM2 channel1 PWMPWM waveform pinCH1->PA0
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0; //CH1
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;  //AF push-pull
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);//InitGPIO
 
   //InitTIM2
	TIM_TimeBaseStructure.TIM_Period = arr; //Auto-reload period loaded at next update event
	TIM_TimeBaseStructure.TIM_Prescaler =psc; //Prescaler value dividing the TIMxclock frequency 
	TIM_TimeBaseStructure.TIM_ClockDivision = 0; //Set clock division:TDTS = Tck_tim
	TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;  //TIMUp-count mode
	TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure); //byTIM_TimeBaseInitStructInit with params in TIMx time base unit
	
	//InitTIM2 Channe PWMmode	 
	TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1; //Select timer mode:TIMPWM mode1
 	TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable; //Compare output enable
	TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High; //Output polarity:TIMOutput compare polarity high
	
	TIM_OC1Init(TIM2, &TIM_OCInitStructure);  //byTspecified of ParamInitperipheralTIM2 OC1
  
	TIM_OC1PreloadConfig(TIM2, TIM_OCPreload_Enable);  //EnableTIM2atCCR1 preload register on
	
	TIM_Cmd(TIM2, ENABLE);  //EnableTIM2
}



// Pulse width values (ARR=1999, PSC=719 , maps to 20ms  period)
// 0deg corresponding 0.5ms -> CCR = 50
// 180deg corresponding 2.5ms -> CCR = 250
#define SERVO_MIN_PULSE 50
#define SERVO_MAX_PULSE 250

/**
 * @brief  Set servo to a given angle
 * @param  angle: Target angle, range 0~180. Out-of-range is clamped to nearest bound.
 */
void Servo_SetAngle(uint8_t angle)
{
    // Clamp
    if (angle > 180) {
        angle = 180;
    }
    // Linearly map angle to CCR  value
    uint16_t pulse = SERVO_MIN_PULSE +
                     (uint32_t)(angle) * (SERVO_MAX_PULSE - SERVO_MIN_PULSE) / 180;
    // Set compare register
    TIM_SetCompare1(TIM2, pulse);
    // Delay to let servo move
    Delay_ms(500);
}





