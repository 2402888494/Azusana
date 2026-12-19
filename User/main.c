#include "stm32f10x.h"
#include "Delay.h"
#include "LED.h"
#include "TIM3_PWM.h"
#include "MOTOR.h"
#include "OLED.h"
#include "USART1.h"
#include "Servo.h"
#include "Protocol.h"

extern u8 RxData;

/*
 * Protocol-decoder version of main:
 *  - Task 1: UART receives 5-byte frame -> decoder state machine -> Protocol_GetFrame gets CH/VAL
 *  - CH=0x01 motor channel: VAL 0=stop / 1=forward / 2=back / 3=left / 4=right
 *  - CH=0x02 servo channel: VAL is the angle directly (non-blocking TIM2 CCR write)
 *  - OLED keeps showing the last received byte for verification
 */

static void Servo_SetAngleFast(uint8_t angle)
{
	uint16_t pulse;
	if (angle > 180) angle = 180;
	pulse = 50 + (uint16_t)((uint32_t)angle * 200 / 180);  /* 0deg=CCR50, 180deg=CCR250 */
	TIM_SetCompare1(TIM2, pulse);
}

int main(void)
{
	u8 ch, val;

	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

	TIM3_PWM_Init(7199,1);        /* TIM3 PWM 5KHz, L298N speed control */
	MOTOR_GPIO_Init();            /* PB5~PB8 -> IN1~IN4 */
	LED_Init();

	OLED_Init();
	OLED_ColorTurn(0);
	OLED_DisplayTurn(0);
	OLED_Clear();
	OLED_ShowString(0,0,"Decode Demo",16,1);
	OLED_ShowString(0,16,"RX:",16,1);
	OLED_ShowString(0,32,"CH:",16,1);
	OLED_Refresh();

	USART1_Init(9600);            /* UART1 9600, for JDY-31 / JDY-41 module */
	myServo_Init(1999,719);       /* TIM2 CH1 / PA0, 50Hz servo */
	Servo_SetAngleFast(90);       /* center */

	while(1)
	{
		/* Task 1 core: fetch the decoded frame */
		if (Protocol_GetFrame(&ch, &val))
		{
			OLED_ShowNum(40,32, ch, 2,16,1);   /* show decoded channel number */

			if (ch == PROTO_CH_MOTOR)
			{
				/* Task 4/5: motor channel */
				switch (val)
				{
					case 0: Set_Car_Speed(0,0);        break;  /* stop */
					case 1: Set_Car_Speed(5500,5500);  break;  /* forward */
					case 2: Set_Car_Speed(-5000,-5000); break;  /* backward */
					case 3: Set_Car_Speed(-5000,5000);  break;  /* turn left */
					case 4: Set_Car_Speed(5000,-5000);  break;  /* turn right */
					default: break;
				}
			}
			else if (ch == PROTO_CH_SERVO)
			{
				/* Task 3: servo channel, VAL is the angle */
				Servo_SetAngleFast(val);
			}
		}

		OLED_ShowNum(40,16, RxData, 2,16,1);   /* last received byte */
		OLED_Refresh();
		Delay_ms(10);
	}
}
