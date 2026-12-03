/* ============================================================
 * 有源蜂鸣器驱动 —— PB12，低电平触发
 *
 * 【有源 和 无源 的区别】
 *   有源蜂鸣器：内部带振荡电路，给电就响，响的频率固定。
 *              控制简单，只能 ON / OFF。
 *   无源蜂鸣器：内部只有线圈，必须给它 PWM 方波才响，
 *              改变方波频率就能变调（能弹歌）。
 *
 * 本项目用的是有源，所以只需要开关 GPIO，不需要定时器 PWM。
 *
 * 【低电平触发是什么意思】
 * 模块板上通常有个三极管做驱动（因为 IO 口电流不够），
 * 采用 PNP 接法时，IO 输出低电平 → 三极管导通 → 蜂鸣器得电响。
 * 所以：
 *   响   = GPIO_ResetBits（输出 0）
 *   不响 = GPIO_SetBits  （输出 1）
 *
 * 如果写反了，表现是「一上电就响，程序里再怎么写都是响」。
 * ============================================================ */

#include "stm32f10x.h"

void Buzzer_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    /* 推挽输出：需要一个明确的高低电平去控制三极管 */
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_12;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* 初始化后置高 = 不响。上电先安静，避免开机一声"嘀" */
    GPIO_SetBits(GPIOB, GPIO_Pin_12);
}

void Buzzer_ON(void)
{
    GPIO_ResetBits(GPIOB, GPIO_Pin_12);     /* 输出低 → 响 */
}

void Buzzer_OFF(void)
{
    GPIO_SetBits(GPIOB, GPIO_Pin_12);       /* 输出高 → 停 */
}

/* 翻转：响变停、停变响。按键切换状态时用这个最方便 */
void Buzzer_Turn(void)
{
    if (GPIO_ReadOutputDataBit(GPIOB, GPIO_Pin_12) == 0)
        GPIO_SetBits(GPIOB, GPIO_Pin_12);
    else
        GPIO_ResetBits(GPIOB, GPIO_Pin_12);
}
