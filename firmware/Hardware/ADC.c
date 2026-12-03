#include "stm32f10x.h"
#include "ADC.h"

void MyADC_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    ADC_InitTypeDef  ADC_InitStructure;

    /* ---------- 1. 开时钟 ---------- */
    /* GPIOA 要给 PA0 用，ADC1 是转换器本体，两个都得开。
       少了 GPIO 时钟，PA0 配不动，读出来永远是 0。 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1, ENABLE);

    /* ---------- 2. ADC 时钟分频 ---------- */
    /* ADC 自己的时钟来自 PCLK2（72MHz），但 ADC 最高只允许 14MHz。
       72 / 6 = 12MHz，在范围内。
       改成 Div2 就是 36MHz，超频，读数会飘甚至不准。 */
    RCC_ADCCLKConfig(RCC_PCLK2_Div6);

    /* ---------- 3. PA0 配成模拟输入 ---------- */
    /* 注意是 GPIO_Mode_AIN，不是 IN_FLOATING。
       AIN 会断开引脚内部的数字输入电路，避免数字侧干扰模拟信号。
       配成浮空输入也能读到值，但噪声明显更大。 */
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AIN;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_0;      /* PA0 = ADC1_IN0 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; /* AIN 模式下速度无效，填上是为了不留未初始化成员 */
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* ---------- 4. ADC 工作参数 ---------- */
    /* Independent：只用 ADC1，不搞双 ADC 同步，本项目用不到
       ScanConvMode 关：只转一个通道。如果开了，必须配规则组序列，否则行为不可预期
       ContinuousConvMode 关：转一次停一次，由软件触发。开着的话它自己一直转，
                                功耗高且不好控制采样节奏
       ExternalTrigConv_None：软件触发（调用 ADC_SoftwareStartConvCmd 才转）
       DataAlign_Right：12 位结果右对齐，读到 0-4095。左对齐的话数值要自己右移 4 位
       NbrOfChannel = 1：规则组里 1 个通道 */
    ADC_InitStructure.ADC_Mode               = ADC_Mode_Independent;
    ADC_InitStructure.ADC_ScanConvMode       = DISABLE;
    ADC_InitStructure.ADC_ContinuousConvMode = DISABLE;
    ADC_InitStructure.ADC_ExternalTrigConv   = ADC_ExternalTrigConv_None;
    ADC_InitStructure.ADC_DataAlign          = ADC_DataAlign_Right;
    ADC_InitStructure.ADC_NbrOfChannel       = 1;
    ADC_Init(ADC1, &ADC_InitStructure);

    /* ---------- 5. 使能 ADC ---------- */
    ADC_Cmd(ADC1, ENABLE);

    /* ---------- 6. 校准（这两步不能省） ---------- */
    /* ADC 内部有电容，每次上电的初始状态不一致。
       不校准的话，同一个电压每次读数可能差几十个 LSB，
       做光敏这种要看变化趋势的还行，做精密测量就废了。 */
    ADC_ResetCalibration(ADC1);
    while (ADC_GetResetCalibrationStatus(ADC1) == SET);  /* 等复位完成，不等会校准失败 */

    ADC_StartCalibration(ADC1);
    while (ADC_GetCalibrationStatus(ADC1) == SET);       /* 等校准完成 */
}


uint16_t ADC_Read(uint8_t ADC_Channel)
{
    /* 告诉 ADC：这次转哪个通道、在规则组里排第 1 个、采样时间多长。
       采样时间 = ADC 采样保持电路给内部电容充电的时间。
       光敏电阻经过 10k 分压后内阻较大，充电慢，采样时间短了读数会偏低且不稳。
       55.5 个周期在 12MHz 下约 4.6us，够用。 */
    ADC_RegularChannelConfig(ADC1, ADC_Channel, 1, ADC_SampleTime_55Cycles5);

    /* 软件启动一次转换（因为 ContinuousConvMode 关了） */
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);

    /* 等转换结束标志 EOC。
       EOC 置位表示结果已经放进数据寄存器了。
       读走数据后硬件自动清 EOC，不用手动清。 */
    while (ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC) == RESET);

    /* 返回 0-4095 的原始值。要换算成电压：V = raw * 3.3 / 4096 */
    return ADC_GetConversionValue(ADC1);
}
