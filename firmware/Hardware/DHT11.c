/* ============================================================
 * DHT11 温湿度传感器驱动 —— 第一级：起始信号 + 响应检测
 *
 * 【单总线到底是什么】
 * 普通的 I2C 有两根线（时钟 + 数据），SPI 有四根。
 * 单总线只有一根数据线，时钟不靠单独的线传，而是靠
 * 「电平持续了多久」来表达信息 —— 所以叫"单总线"。
 *
 * 代价是：主机和从机必须对延时极其敏感。
 * 你的 Delay_us 如果偏差 5us，0 和 1 就分不清了。
 *
 * 【一根线怎么做双向通信】
 * 同一根线，有时候主机驱动，有时候 DHT11 驱动。
 * 所以要在两种 GPIO 模式之间来回切换：
 *
 *   输出模式（推挽 PP）：主机主动把线拉低或拉高
 *   输入模式（上拉 IPU）：主机放手不驱动，
 *                        靠外部 4.7k 上拉电阻把线拉高，
 *                        同时主机可以读这根线现在是高还是低
 *
 * 【一次读取的完整时序】
 *   主机拉低 ≥18ms  → 主机释放 20~40us
 *   → DHT11 拉低 80us → DHT11 拉高 80us
 *   → 40 bit 数据（每位：50us 低 + 26/70us 高）
 *   → 校验
 * ============================================================ */

#include "stm32f10x.h"
#include <stdio.h>
#include "Delay.h"
#include "DHT11.h"

/* 引脚定义放成宏，以后换引脚只改这两行，不用全文搜索 */
#define DHT11_PORT  GPIOA
#define DHT11_PIN   GPIO_Pin_7
/* 直接读 GPIOA 输入寄存器 IDR，绕过库函数，比函数调用快十几倍 */
#define DHT11_PIN_READ()   ((GPIOA->IDR & GPIO_Pin_7) != 0)


/* TIM2 配成 1MHz 自由计数，专门给 DHT11 量时间用
   72MHz 定时器时钟 / 72 = 1MHz，每计一次就是 1us。
   硬件计数不受 CPU 速度影响，比软件循环准得多 */



/* ============================================================
 * TIM3_CH2 输入捕获（PA7）
 *
 * 为什么用输入捕获：轮询 GPIO 一次要约 1us，
 * 而 DHT11 最短的位只有 26us，边界误差会累积到错位。
 * 输入捕获由硬件在边沿到来的瞬间记录计数器值，
 * 分辨率 1/72MHz = 13.9ns，CPU 完全不参与。
 * ============================================================ */

#define CAP_MAX   96                     /* 边沿个数上限：3 个响应边沿 + 80 个数据边沿 */

volatile uint16_t CapBuf[CAP_MAX];       /* 每个边沿的时间戳，单位 us */
volatile uint8_t  CapCnt;                /* 已捕获的边沿数 */

static void TIM3_CapInit(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    TIM_ICInitTypeDef       TIM_ICInitStructure;
    NVIC_InitTypeDef        NVIC_InitStructure;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    /* 时基 1MHz：72MHz / 72 = 1MHz，1 个计数 = 1us */
    TIM_TimeBaseStructure.TIM_Prescaler         = 72 - 1;
    TIM_TimeBaseStructure.TIM_Period            = 0xFFFF;
    TIM_TimeBaseStructure.TIM_CounterMode       = TIM_CounterMode_Up;
    TIM_TimeBaseStructure.TIM_ClockDivision     = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM3, &TIM_TimeBaseStructure);

    /* CH2 双边沿捕获：上升沿和下降沿都记 */
    TIM_ICInitStructure.TIM_Channel     = TIM_Channel_2;
    TIM_ICInitStructure.TIM_ICPolarity  = TIM_ICPolarity_BothEdge;
    TIM_ICInitStructure.TIM_ICSelection = TIM_ICSelection_DirectTI;
    TIM_ICInitStructure.TIM_ICPrescaler = TIM_ICPSC_DIV1;
    TIM_ICInitStructure.TIM_ICFilter    = 0x03;      /* 滤掉抖动，够用不误伤 */
    TIM_ICInit(TIM3, &TIM_ICInitStructure);
    /* 标准库偶发漏置 CC2NP，手动补上：
       CC2E  = 通道 2 捕获使能
       CC2P  = 上升沿捕获
       CC2NP = 下降沿捕获
       两个沿都置才是真正的双边沿 */
    TIM3->CCER |= (uint16_t)(TIM_CCER_CC2E | TIM_CCER_CC2P | TIM_CCER_CC2NP);

    TIM_ITConfig(TIM3, TIM_IT_CC2, ENABLE);

    NVIC_InitStructure.NVIC_IRQChannel                   = TIM3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;   /* 最高优先级，别被别的中断打断 */
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    TIM_Cmd(TIM3, ENABLE);
}

/* 捕获中断：每来一个边沿，把当前计数器值存进数组 */
void TIM3_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM3, TIM_IT_CC2) != RESET)
    {
        TIM_ClearITPendingBit(TIM3, TIM_IT_CC2);

        if (CapCnt < CAP_MAX)
            CapBuf[CapCnt++] = TIM_GetCapture2(TIM3);
    }
}


/* 切换成「输出」模式：让主机可以驱动总线
   用推挽（Out_PP）而不是开漏，因为推挽能主动输出高电平，
   驱动能力更强，18ms 的长拉低更稳定 */
static void DHT11_ModeOut(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Pin   = DHT11_PIN;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT, &GPIO_InitStructure);
}


/* 切换成「输入」模式：主机放手，只负责读
   用上拉输入（IPU），这样即使外部上拉电阻忘了接，
   内部弱上拉也能把线拉到高电平，不至于读出一片低电平。
   但内部上拉只有 40k 左右，边沿太慢，正式使用仍需外部 4.7k */
static void DHT11_ModeIn(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Pin   = DHT11_PIN;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT, &GPIO_InitStructure);
}


/* 初始化：只在 main 开头调用一次
   做的事就是开时钟 + 把引脚配成输出 + 置高电平。
   置高很重要：总线空闲时必须是高电平，
   如果初始是低电平，DHT11 会以为读数据开始了 */
void DHT11_Init(void)
{
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    TIM3_CapInit();             /* PA7 的双边沿输入捕获 */

    DHT11_ModeOut();
    GPIO_SetBits(DHT11_PORT, DHT11_PIN);
}




/* 诊断函数：不发起始信号，只读一次总线电平
   返回 1 = 总线空闲时为高（正常，上拉有效）
   返回 0 = 总线一直低（有东西在拉低：接错针 / 电阻接到了 GND / 模块坏） */


/* ------------------------------------------------------------
 * 读完整一帧：40 bit = 5 个字节
 *
 *   buf[0] 湿度整数    buf[1] 湿度小数（DHT11 恒为 0）
 *   buf[2] 温度整数    buf[3] 温度小数（DHT11 恒为 0）
 *   buf[4] 校验和 = 前 4 个字节相加的低 8 位
 *
 * 返回值：0=成功  1=起始信号失败  2=校验失败
 * 校验失败时不写 *Temp / *Humi，让上层保留上一帧的旧值，
 * 比显示一堆乱数要好。
 * ------------------------------------------------------------ */
uint8_t DHT11_Read(uint8_t *Temp, uint8_t *Humi)
{
    uint8_t  buf[5];
    uint8_t  i, b, idx, bit;
    uint16_t width;

    /* ---------- 1. 发起始信号 ---------- */
    DHT11_ModeOut();
    GPIO_ResetBits(DHT11_PORT, DHT11_PIN);
    Delay_ms(20);                       /* 拉低 20ms 唤醒 DHT11 */

    GPIO_SetBits(DHT11_PORT, DHT11_PIN);
    Delay_us(30);                       /* 释放总线，保持高 30us */

    /* ---------- 2. 切成输入，清空捕获缓冲，开始记录边沿 ---------- */
    DHT11_ModeIn();
    CapCnt = 0;
    TIM3->CNT = 0;

    /* ---------- 3. 等 5ms，覆盖完整 40 位（约 4.8ms） ---------- */
    Delay_ms(5);

    /* ---------- 4. 解码 ----------
       本通道只捕获下降沿，相邻边沿的间隔 = 一位的整位宽度：
         bit 0 约 76us（50 低 + 26 高）
         bit 1 约 120us（50 低 + 70 高）
       41 个边沿 = 40 个间隔 = 正好 40 位，第 1 个间隔就是第 1 位 */
    if (CapCnt < 41) return 1;          /* 边沿数不够，数据不完整 */

    for (i = 0; i < 5; i++)
    {
        buf[i] = 0;
        for (b = 0; b < 8; b++)
        {
            idx   = (uint8_t)(i * 8 + b);
            width = (uint16_t)(CapBuf[idx + 1] - CapBuf[idx]);
            bit   = (width > 100) ? 1 : 0;  /* 76us=0，120us=1，100 是分界 */
            buf[i] = (uint8_t)((buf[i] << 1) | bit);
        }
    }

    /* 校验：前 4 字节求和，取低 8 位，应等于第 5 字节 */
    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
        return 2;

    *Humi = buf[0];                         /* DHT11 小数位恒为 0，只用整数部分 */
    *Temp = buf[2];

    return 0;
}
