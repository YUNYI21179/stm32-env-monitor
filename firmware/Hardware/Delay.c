#include "stm32f10x.h"
#include "Delay.h"

/*
 * 延时方案说明（两条独立时间基准，互不干扰）：
 *   Delay_us  -> DWT 周期计数器 CYCCNT。72MHz 下 1 个计数 = 1/72 us。
 *                不依赖中断，被中断打断也不影响计时准确性，适合 DHT11 时序。
 *   Delay_GetTick -> SysTick 1ms 中断累加。只做毫秒级时间片调度。
 *
 * 为什么不用 SysTick 做 us 延时：SysTick 若同时承担 1ms 中断和 us 轮询，
 * 每次 Delay_us 重配 LOAD/VAL 都会打乱中断节奏，两者互相破坏。
 *
 * 为什么不能一次装载 LOAD = xms * 72000：
 *   SysTick->LOAD 是 24 位寄存器，最大 16777215，72MHz 下约 233ms。
 *   超过此值直接截断，实际延时远小于预期。
 *
 * 关于 DWT 宏定义：本工程 StdPeriph V3.5.0 附带的 core_cm3.h 为 CMSIS 1.30（2011），
 * 该版本只定义了 CoreDebug，未定义 DWT_Type，直接用 DWT-> 会编译报错。
 * 这里按 ARM Cortex-M3 技术参考手册的固定地址自行声明，不改动库文件，
 * 避免影响其他模块和后续库升级。
 */

#define DWT_BASE_ADDR           (0xE0001000UL)
#define DWT_CTRL_REG            (*(volatile uint32_t *)(DWT_BASE_ADDR + 0x00UL))
#define DWT_CYCCNT_REG          (*(volatile uint32_t *)(DWT_BASE_ADDR + 0x04UL))
#define DWT_CTRL_CYCCNTENA      (1UL << 0)

static volatile uint32_t s_tick = 0;
static uint8_t s_dwt_ok = 0;

/* DWT 不可用时的兜底延时：约 1us 空循环一次，误差大，仅供程序不挂死 */
static void Delay_usFallback(uint32_t xus)
{
    while (xus--)
    {
        for (volatile uint32_t i = 0; i < 12; i++)
        {
            __NOP();
        }
    }
}

void Delay_Init(void)
{
    uint32_t t0;

    /* 1. 使能 DWT 周期计数器 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT_CYCCNT_REG = 0;
    DWT_CTRL_REG |= DWT_CTRL_CYCCNTENA;

    /* 2. 校验 CYCCNT 是否真的在走，防止某些环境下停摆导致 while 死等 */
    t0 = DWT_CYCCNT_REG;
    for (volatile uint32_t i = 0; i < 200; i++)
    {
        __NOP();
    }
    s_dwt_ok = (DWT_CYCCNT_REG != t0) ? 1 : 0;

    /* 3. SysTick 配 1ms 中断，提供 Delay_GetTick 的毫秒计数 */
    SysTick_Config(SystemCoreClock / 1000);
}

void Delay_us(uint32_t xus)
{
    uint32_t start;
    uint32_t ticks;

    if (!s_dwt_ok)
    {
        Delay_usFallback(xus);
        return;
    }

    start = DWT_CYCCNT_REG;
    ticks = xus * (SystemCoreClock / 1000000UL);

    /* 无符号减法，CYCCNT 回绕（约 59.6s 一次）时仍正确 */
    while ((DWT_CYCCNT_REG - start) < ticks)
    {
        ;
    }
}

void Delay_ms(uint32_t xms)
{
    while (xms--)
    {
        Delay_us(1000);
    }
}

uint32_t Delay_GetTick(void)
{
    return s_tick;
}

void Delay_TickHandler(void)
{
    s_tick++;
}
