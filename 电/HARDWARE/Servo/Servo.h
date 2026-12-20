#ifndef __Servo_H
#define __Servo_H	
#include "sys.h"


/*
*** TIM2  Configure timer2PWMandControlSG90servo ***

*** PWMFrequency:50Hz ***

*** Interface:PA0->servo1   PA1->servo2   PA2->servo3   PA3->servo4 ***



*/

void myServo_Init(u16 arr,u16 psc);

void Servo_SetAngle(uint8_t angle);


#endif
