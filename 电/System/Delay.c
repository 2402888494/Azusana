#include "stm32f10x.h"

/**
  * @brief  Microsecond delay
  * @param  xus Delay, range:0~233015
  * @retval None
  */
void Delay_us(uint32_t xus)
{
	SysTick->LOAD = 72 * xus;				//Set timer reload value
	SysTick->VAL = 0x00;					//Clear current counter
	SysTick->CTRL = 0x00000005;				//Set clock source toHCLK, start timer
	while(!(SysTick->CTRL & 0x00010000));	//Wait until count reaches0
	SysTick->CTRL = 0x00000004;				//Stop timer
}

/**
  * @brief  Millisecond delay
  * @param  xms Delay, range:0~4294967295
  * @retval None
  */
void Delay_ms(uint32_t xms)
{
	while(xms--)
	{
		Delay_us(1000);
	}
}
 
/**
  * @brief  Second delay
  * @param  xs Delay, range:0~4294967295
  * @retval None
  */
void Delay_s(uint32_t xs)
{
	while(xs--)
	{
		Delay_ms(1000);
	}
} 
