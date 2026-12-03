/* ============================================================
 * LED 驱动 —— 外接两颗 LED，PA1 和 PA2
 *
 * 【电平逻辑：为什么是「低电平点亮」】
 * LED 是有极性的：长脚（阳极）接 3.3V，短脚（阴极）经限流电阻
 * 接 GPIO。GPIO 输出低电平时，电流从 3.3V 流过 LED 进 GPIO，
 * 灯亮；输出高电平时两端都是 3.3V，没有电压差，灯灭。
 *
 * 所以：
 *   点亮 = GPIO_ResetBits（输出 0）
 *   熄灭 = GPIO_SetBits  （输出 1）
 *
 * 接反了不会烧，只是逻辑全反过来 —— 亮变成灭，灭变成亮。
 *
 * 【为什么必须串限流电阻】
 * LED 内阻很小，直接接 3.3V 会瞬间电流过大烧掉，
 * 也超过 STM32 引脚 25mA 的最大输出能力。串 1k 左右，
 * 电流控制在 3mA 上下，够亮也安全。
 * ============================================================ */

#include "stm32f10x.h"

void LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    /* 开 GPIOA 时钟。不开的话下面配引脚无效，灯不会亮也不会报错 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    /* 推挽输出（Out_PP）：能主动输出高和低两种电平。
       如果是开漏（Out_OD），只能输出低，高电平要靠外部上拉，
       直接驱动 LED 会驱动不起来 */
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_1 | GPIO_Pin_2;   /* 一次配两个引脚 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;          /* 驱动 LED 用不着高速，填 2MHz 也行 */
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* 初始化后先置高，即两颗灯都是灭的。
       不设的话上电瞬间引脚电平不确定，可能闪一下 */
    GPIO_SetBits(GPIOA, GPIO_Pin_1 | GPIO_Pin_2);
}

/* LED1 = PA1 */
void LED1_ON(void)
{
    GPIO_ResetBits(GPIOA, GPIO_Pin_1);      /* 输出低 → 点亮 */
}

void LED1_OFF(void)
{
    GPIO_SetBits(GPIOA, GPIO_Pin_1);        /* 输出高 → 熄灭 */
}

/* 翻转：亮变灭、灭变亮
   注意这里读的是「输出寄存器 ODR」，不是输入寄存器 IDR。
   输出模式下想回读自己刚写出去的值，要读 ODR */
void LED1_Turn(void)
{
    if (GPIO_ReadOutputDataBit(GPIOA, GPIO_Pin_1) == 0)
        GPIO_SetBits(GPIOA, GPIO_Pin_1);
    else
        GPIO_ResetBits(GPIOA, GPIO_Pin_1);
}

/* LED2 = PA2，逻辑与 LED1 完全相同 */
void LED2_ON(void)
{
    GPIO_ResetBits(GPIOA, GPIO_Pin_2);
}

void LED2_OFF(void)
{
    GPIO_SetBits(GPIOA, GPIO_Pin_2);
}

void LED2_Turn(void)
{
    if (GPIO_ReadOutputDataBit(GPIOA, GPIO_Pin_2) == 0)
        GPIO_SetBits(GPIOA, GPIO_Pin_2);
    else
        GPIO_ResetBits(GPIOA, GPIO_Pin_2);
}
