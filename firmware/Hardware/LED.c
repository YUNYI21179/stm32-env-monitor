#include "stm32f10x.h"
#include "LED.h"

/* Blue Pill 板载 LED：PC13，低电平点亮，高电平熄灭 */
#define LED_PORT    GPIOC
#define LED_PIN     GPIO_Pin_13
#define LED_RCC     RCC_APB2Periph_GPIOC

void LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(LED_RCC, ENABLE);

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Pin   = LED_PIN;
    GPIO_Init(LED_PORT, &GPIO_InitStructure);

    LED_Off();
}

void LED_On(void)
{
    GPIO_ResetBits(LED_PORT, LED_PIN);
}

void LED_Off(void)
{
    GPIO_SetBits(LED_PORT, LED_PIN);
}

void LED_Toggle(void)
{
    LED_PORT->ODR ^= LED_PIN;
}
