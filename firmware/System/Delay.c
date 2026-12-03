/* ============================================================
 * 延时模块（SysTick 轮询实现）
 *
 * 【SysTick 是什么】
 * Cortex-M3 内核自带的一个 24 位递减计数器，原本给 RTOS 做
 * 系统节拍用的。这里拿它当普通定时器，做精确延时。
 *
 * 24 位意味着最大值 2^24 = 16777215。
 * 72MHz 下最多计 16777215 / 72000000 ≈ 233ms ——
 * 这就是 Delay_us 参数上限 233015 的来源。
 * 想要更长的延时，只能在 Delay_ms 里循环调用 Delay_us。
 *
 * 【CTRL 寄存器的几个位】
 *   bit0 ENABLE      1 = 启动计数，0 = 停止
 *   bit1 TICKINT     1 = 计数到 0 产生中断（这里不用，所以是 0）
 *   bit2 CLKSOURCE   1 = 用内核时钟 HCLK(72MHz)，0 = HCLK/8
 *   bit16 COUNTFLAG  计数到 0 时硬件置 1，读一次自动清零
 *
 * 所以 0x00000005 = bit2 + bit0 = 用 72MHz + 启动
 *      0x00000004 = 只留 CLKSOURCE，等于停止计数
 * ============================================================ */

#include "stm32f10x.h"

/* 微秒级延时，参数范围 0 ~ 233015
   原理：设定计数值 → 启动 → 死等 COUNTFLAG → 关闭
   注意这是「阻塞式」延时，CPU 在这期间什么都不能干 */
void Delay_us(uint32_t xus)
{
    SysTick->LOAD = 72 * xus;               /* 72MHz 下 1us 走 72 个计数，所以乘 72 */
    SysTick->VAL  = 0x00;                   /* 清空当前计数值，从 LOAD 开始重新往下数 */
    SysTick->CTRL = 0x00000005;             /* 时钟源 HCLK + 启动计数 */
    while (!(SysTick->CTRL & 0x00010000));  /* bit16 是 COUNTFLAG，数到 0 置位，等到它 */
    SysTick->CTRL = 0x00000004;             /* 关掉计数，省电也避免影响下次 */
}

/* 毫秒级延时
   为什么不直接 LOAD = 72 * xms * 1000：
   因为 LOAD 只有 24 位，超过 233ms 会被截断，
   实际延时远小于预期。所以只能 1ms 一次地循环 */
void Delay_ms(uint32_t xms)
{
    while (xms--)
    {
        Delay_us(1000);
    }
}

/* 秒级延时，同理循环毫秒 */
void Delay_s(uint32_t xs)
{
    while (xs--)
    {
        Delay_ms(1000);
    }
}
