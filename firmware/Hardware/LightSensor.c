/* ============================================================
 * 光敏传感器 —— 数字量输出（DO），PB13
 *
 * 【这个模块有两个输出，别混淆】
 *   4 针模块：VCC / GND / DO / AO
 *
 *   DO（Digital Output，数字输出）
 *     → 模块板上有 LM393 比较器，把光敏的模拟电压和
 *       电位器设定的阈值比一比，输出纯高低电平
 *     → 只能告诉你「亮」还是「暗」，接普通 GPIO 就能读
 *     → 就是本文件做的事，接 PB13
 *
 *   AO（Analog Output，模拟输出）
 *     → 直接把分压后的模拟电压送出来
 *     → 能读出「有多亮」，必须接 ADC 引脚（PA0）
 *     → 在 ADC.c 里处理
 *
 * 【为什么用上拉输入 IPU】
 * 模块的 DO 通过 LM393 输出，属于开漏或推挽结构，
 * 配上拉输入能保证高电平时电平稳定，不会被干扰拉低。
 * 另外即使模块的 DO 断开，上拉也能让程序读到确定的 1，
 * 而不是悬空乱跳。
 * ============================================================ */

#include "stm32f10x.h"

void LightSensor_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    /* 上拉输入：不驱动引脚，只读电平 */
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_13;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
}

/* 读一次 DO 电平，返回 0 或 1
   1 还是 0 代表亮还是暗，取决于模块电位器怎么调的，
   不同模块方向可能相反 —— 实测一次就知道了，
   所以代码里不要在含义上写死，判断时用实测结果 */
uint8_t LightSensor_Get(void)
{
    return GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_13);
}
