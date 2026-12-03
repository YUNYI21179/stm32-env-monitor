/* ============================================================
 * 串口驱动（USART1） + printf 重定向
 *
 * 引脚：PA9 = TX（发）   PA10 = RX（收）
 * 参数：115200 波特率、8 数据位、1 停止位、无校验（简称 8N1）
 *
 * 【串口在硬件上是什么】
 * USART 是芯片里一个独立的硬件模块，不是 CPU 用软件模拟的。
 * 你只要告诉它「发多快、发几位、要不要校验」，
 * 它就自己把数据一位一位地按时间顺序推到 TX 引脚上 ——
 * 这个过程 CPU 完全不用管。
 *
 * 所以 CPU 只做三件事：
 *   1. 给这个模块上电（开时钟）
 *   2. 告诉它参数（USART_Init）
 *   3. 把要发的字节塞进数据寄存器，等它发完
 * ============================================================ */

#include "stm32f10x.h"
#include <stdio.h>                      /* fputc 的参数里要用 FILE 类型 */
#include "Serial.h"

void Serial_Init(void)
{
    GPIO_InitTypeDef  GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

    /* ---------- 1. 开时钟 ----------
       USART1 挂在 APB2 总线上，GPIOA 也在 APB2，两个一起开。
       不开时钟的话，后面所有寄存器写进去都没反应，也不报错 ——
       串口会安静地什么都不发，最难查的一类问题 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA, ENABLE);

    /* ---------- 2. 配 TX 引脚 PA9 ----------
       必须是「复用推挽」AF_PP：
         Out_PP   = GPIO 自己控制引脚电平
         AF_PP    = 引脚交给 USART 外设去驱动
       配成 Out_PP 的话，USART 想发数据但引脚被 GPIO 占着，
       结果就是什么都发不出去 */
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* ---------- 3. 配 RX 引脚 PA10 ----------
       浮空输入：不加上下拉，电平完全由外部 CH340 决定。
       这里不能配上拉，否则 CH340 没接时会被内部拉高，
       看起来"一直有数据但读不出来" */
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_10;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* ---------- 4. 配通信参数 ----------
       这一组必须和对面（CH340 / 串口助手）完全一致，
       差一个参数就是满屏乱码 */
    USART_InitStructure.USART_BaudRate            = 115200;   /* 每秒 115200 位 */
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;  /* 一帧 8 位数据 */
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;     /* 1 位停止位 */
    USART_InitStructure.USART_Parity              = USART_Parity_No;      /* 无校验 */
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None; /* 无流控 */
    USART_InitStructure.USART_Mode                = USART_Mode_Tx | USART_Mode_Rx;  /* 收发都要 */

    USART_Init(USART1, &USART_InitStructure);

    /* ---------- 5. 使能 ----------
       配置写完还不会工作，必须 Cmd 打开开关。
       这一步漏了，参数全对也没数据 */
    USART_Cmd(USART1, ENABLE);
}


/* 发送一个字节
   流程：塞进数据寄存器 → 等硬件把它移出去 → 返回
   TXE（发送寄存器空）置位表示上一个字节已经被搬进移位寄存器，
   可以塞下一个了。不等的话连续发送会丢字节 */
void Serial_SendByte(uint8_t Byte)
{
    USART_SendData(USART1, Byte);
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
}


/* printf 重定向
   原理：标准库的 printf 内部对每个字符调用一次 fputc。
   库里默认的 fputc 是往调试器窗口发；
   这里我们自己实现一个同名函数，链接时就会用我们这份，
   printf 的输出自然改道到串口。

   返回 ch 是约定：返回成功输出的字符，返回 EOF 表示失败。 */
int fputc(int ch, FILE *f)
{
    Serial_SendByte((uint8_t)ch);
    return ch;
}
