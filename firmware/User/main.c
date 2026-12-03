/* ============================================================
 * 环境监测终端 · 主程序
 *
 * 功能：光敏光照采集（模拟 + 数字）、DHT11 温湿度、OLED 显示、串口输出
 * 引脚：OLED=PB8/PB9  按键=PB1/PB11  蜂鸣器=PB12  LED=PC13
 *       光敏DO=PB13   光敏AO=PA0      串口=PA9/PA10  DHT11=PA11
 * ============================================================ */

/* ---------- 头文件 ---------- */
#include "stm32f10x.h"      /* CMSIS 内核定义 + 标准外设库总入口，所有 .c 都必须有 */
#include "Delay.h"          /* Delay_us / Delay_ms，SysTick 实现 */
#include "OLED.h"           /* 0.96 寸 OLED，软件 I2C，占用 PB8(SCL) / PB9(SDA) */
#include "Key.h"            /* 按键扫描，PB1 / PB11，带上拉和 20ms 消抖 */
#include "LED.h"            /* 板载 LED，PC13，低电平点亮 */
#include "Buzzer.h"         /* 有源蜂鸣器，PB12，低电平触发 */
#include "LightSensor.h"    /* 光敏模块的数字输出 DO，PB13，只有 0/1 */
#include "ADC.h"            /* ADC 外设，读光敏模块的模拟输出 AO，PA0 */
#include "Serial.h"         /* USART1 + printf 重定向，PA9(TX) / PA10(RX) */
#include "DHT11.h"          /* DHT11 单总线，PA11 */
#include <stdio.h>          /* printf 的原型声明在这里，不加会报隐式声明警告 */

/* ---------- 报警阈值 ----------
   数值是初值，实测后按实际读数调整 */
#define LIGHT_DARK     1000      /* 光敏 raw 低于此值 → 太暗 */
#define LIGHT_BRIGHT   3500      /* 光敏 raw 高于此值 → 太亮 */
#define TEMP_HIGH        32      /* 温度上限 ℃ */
#define HUMI_HIGH        95      /* 湿度上限 %RH（南方冬季 90% 常见，别卡太严） */

/* ---------- 全局变量 ----------
   Keil 默认按 C89 标准编译，变量必须在代码块开头声明，
   不能像 C99 那样在语句中间随手定义，所以统一放函数外 */
uint8_t  KeyNum;            /* 按键键码：0=没按 1=KEY1 2=KEY2 */
uint16_t Raw;               /* 光敏 ADC 原始值，范围 0-4095 */
uint16_t mV;                /* 换算后的电压，单位毫伏 */
uint8_t  DhtRet;            /* DHT11_Start 返回值：0=成功，1/2/3=失败在哪一步 */
uint8_t  Cnt;               /* 计数器，用来把 DHT11 的 1 秒周期和 200ms 主循环隔开 */
uint8_t  Page;                          /* 当前页面：0=实时 1=温湿度 2=极值 */
uint8_t  FakeTemp;                 /* 温度，来自 DHT11 */
uint8_t  FakeHumi;                 /* 湿度，来自 DHT11 */
uint8_t  Alarm;                         /* 0=正常 1=报警中，由阈值判断决定 */

/* 极值统计 */
uint8_t  TempMax, TempMin;
uint8_t  HumiMax, HumiMin;
uint16_t LightMax, LightMin;
uint8_t  ExtInit;                       /* 0=极值还没初始化（等第一次有效读数） */
uint8_t  DhtFailCnt;                    /* DHT11 连续失败次数，≥5 判定传感器掉线 */


int main(void)
{
    /* ========== 第一阶段：初始化 ==========
       顺序不能随便换：
       1. OLED 第一，它是调试时的"眼睛"，
          后面哪个模块初始化失败，至少能在屏上打出来
       注意：本工程用的是江协版 Delay（SysTick 轮询实现），
       没有 Delay_Init 这个函数，上来直接就能调 Delay_us / Delay_ms */
    OLED_Init();
    Delay_ms(100);          /* SSD1306 上电后需要稳定时间，缺这段可能黑屏 */

    OLED_ShowString(1, 1, "Init...");

    /* 3. 本地外设，互相之间没有依赖，顺序随意 */
    LED_Init();
    Key_Init();
    Buzzer_Init();
    LightSensor_Init();     /* PB13 配成上拉输入，读 DO */
    MyADC_Init();           /* PA0 配成模拟输入，配置 ADC1 */
    Serial_Init();          /* USART1 115200 8N1，printf 重定向到串口 */
    DHT11_Init();           /* PA11 先配成推挽输出，总线置高（空闲态） */

    OLED_Clear();
    OLED_ShowString(1, 1, "Ready");

    /* ========== 开启独立看门狗 ==========
       IWDG 由内部 LSI（约 40kHz）驱动，跟主时钟无关 ——
       就算 PLL 挂了、主循环死循环，它照样计时，超时就复位芯片。
       LSI 40kHz / 64 分频 = 625Hz，1 个计数 1.6ms
       重装值 1250 → 超时 2 秒
       主循环 200ms 喂一次，2 秒内能喂 10 次，余量充足

       注意：IWDG 一旦启动就无法关闭，只能复位芯片。
       用 ST-Link 单步调试时如果停在断点上超过 2 秒，芯片会自动复位。 */
    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);   /* 解除 PR/RLR 寄存器写保护 */
    IWDG_SetPrescaler(IWDG_Prescaler_64);
    IWDG_SetReload(1250);
    IWDG_ReloadCounter();
    IWDG_Enable();

    /* ========== 第二阶段：主循环 ==========
       主循环里不用 Delay_ms 做长阻塞（除了末尾这个 200ms 节拍），
       否则按键会失灵、DHT11 时序会被打乱 */
    while (1)
    {
		KeyNum = Key_GetNum();              /* 阻塞式：按住不放会卡在这里，短按没问题 */
        if (KeyNum == 1)
        {
			OLED_Clear();
			Page++;                          /* 按一次翻一页 */
			if (Page >= 3) Page = 0;
		}
        /* ---------- 1. 读光敏模拟量 ---------- */
        Raw = ADC_Read(ADC_Channel_0);      /* 读 PA0，得到 0-4095 */

        /* 换算成毫伏。必须先转 uint32 再乘：
           Raw 最大 4095，4095 × 3300 = 13513500，
           超过 uint16 上限 65535，不转类型会溢出成乱数 */
        mV = (uint16_t)((uint32_t)Raw * 3300 / 4096);

        /* ---------- 2. OLED 显示 ----------
           界面布局固定，只改变量不动标签，
           这样屏幕不会闪，也省 I2C 传输时间 */
		if (Page == 0)
		{
			OLED_ShowString(1, 1, "raw:");
            OLED_ShowNum(1, 5, Raw, 4);                 /* 第 1 行：ADC 原始值 */

            OLED_ShowString(2, 1, "mV:");
            OLED_ShowNum(2, 4, mV, 4);                  /* 第 2 行：电压毫伏 */

            OLED_ShowString(3, 1, "DO:");
            OLED_ShowNum(3, 4, LightSensor_Get(), 1);   /* 第 3 行：光敏数字量 0/1 */

			OLED_ShowString(4, 1, "P1/3");
            /* 报警标记：OLED 不会自动擦除，恢复正常时必须用空格重画，
               否则上一帧的 ALARM 会一直留在屏幕上 */
            if (Alarm) OLED_ShowString(4, 8, "ALARM");
            else       OLED_ShowString(4, 8, "     ");
		}
		else if (Page == 1)
		{
             OLED_ShowString(1, 1, "Temp:");
             OLED_ShowString(2, 1, "Humi:");

             /* 连续失败 5 次以上说明传感器掉线，显示 -- 而不是上一次的旧值。
                否则用户看到 23℃ 会以为是实时数据，其实传感器早就不工作了。 */
             if (DhtFailCnt >= 5)
             {
                 OLED_ShowString(1, 6, "--");
                 OLED_ShowString(1, 9, " ");
                 OLED_ShowString(2, 6, "--");
                 OLED_ShowString(2, 9, " ");
             }
             else
             {
                 OLED_ShowNum(1, 6, FakeTemp, 2);
                 OLED_ShowString(1, 9, "C");
                 OLED_ShowNum(2, 6, FakeHumi, 2);
                 OLED_ShowString(2, 9, "%");
             }

             OLED_ShowString(4, 1, "P2/3");
             if (Alarm) OLED_ShowString(4, 8, "ALARM");
             else       OLED_ShowString(4, 8, "     ");
		}
		else
		{
            /* 第 3 页：极值统计，格式 最大值 / 最小值
               ExtInit 为 0 说明还没读到过有效数据，显示 -- */
            if (ExtInit)
            {
                OLED_ShowString(1, 1, "T: ");
                OLED_ShowNum(1, 4, TempMax, 2);
                OLED_ShowString(1, 7, "/ ");
                OLED_ShowNum(1, 9, TempMin, 2);

                OLED_ShowString(2, 1, "H: ");
                OLED_ShowNum(2, 4, HumiMax, 2);
                OLED_ShowString(2, 7, "/ ");
                OLED_ShowNum(2, 9, HumiMin, 2);

                OLED_ShowString(3, 1, "L: ");
                OLED_ShowNum(3, 4, LightMax, 4);
                OLED_ShowString(3, 9, "/");
                OLED_ShowNum(3, 10, LightMin, 4);
            }
            else
            {
                OLED_ShowString(1, 1, "waiting...");
            }

            OLED_ShowString(4, 1, "P3/3");
            if (Alarm) OLED_ShowString(4, 8, "ALARM");
            else       OLED_ShowString(4, 8, "     ");
		}
        /* 第 4 行留给温湿度，DHT11 第二级做完再填 */

        /* ---------- 3. 串口输出 ----------
           \r\n 是回车+换行，只用 \n 在部分串口助手里不会回到行首 */
        printf("raw=%d mV=%d\r\n", Raw, mV);

        /* ---------- 3.5 阈值判断 ----------
           任一条件超出范围就报警。
           温湿度目前是假数据（26 / 55），不会触发，
           等 DHT11 通了换成真实读数即可自动生效。 */
        if (Raw < LIGHT_DARK || Raw > LIGHT_BRIGHT ||
            FakeTemp > TEMP_HIGH || FakeHumi > HUMI_HIGH ||
            DhtFailCnt >= 5)
        {
            Alarm = 1;
            Buzzer_ON();                    /* 低电平触发，Buzzer_ON 内部拉低 PB12 */
        }
        else
        {
            Alarm = 0;
            Buzzer_OFF();
        }

        /* ---------- 4. DHT11 响应检测 ----------
           DHT11 最小采样周期 1 秒，两次读得太近它会不理我们。
           主循环一圈 200ms，数到 5 圈正好 1 秒，
           所以用 Cnt 做分频，不能每圈都调 DHT11_Start */
        Cnt++;
        if (Cnt >= 5)
        {
            Cnt = 0;
            DhtRet = DHT11_Read(&FakeTemp, &FakeHumi);    /* 一次读完整帧，成功时直接写进这两个变量 */
            printf("T=%d H=%d ret=%d\r\n", FakeTemp, FakeHumi, DhtRet);

            /* 连续失败计数：成功一次清零，失败累加。
               连续 5 次（5 秒）失败就判定传感器掉线，
               屏上显示 -- 并且触发报警。 */
            if (DhtRet != 0)
            {
                if (DhtFailCnt < 255) DhtFailCnt++;
            }
            else
            {
                DhtFailCnt = 0;
            }
        }

        /* ---------- 5. 极值统计 ----------
           光照每轮都更新；温湿度只在 DHT11 读取成功时更新，
           避免读取失败时把上一帧的陈旧值反复当新数据比较。
           第一轮有效读数用来初始化，而不是拿 0 当最小值。 */
        if (!ExtInit)
        {
            LightMax = LightMin = Raw;
        }
        else
        {
            if (Raw > LightMax) LightMax = Raw;
            if (Raw < LightMin) LightMin = Raw;
        }

        if (DhtRet == 0)
        {
            if (!ExtInit)
            {
                TempMax = TempMin = FakeTemp;
                HumiMax = HumiMin = FakeHumi;
                ExtInit = 1;
            }
            else
            {
                if (FakeTemp > TempMax) TempMax = FakeTemp;
                if (FakeTemp < TempMin) TempMin = FakeTemp;
                if (FakeHumi > HumiMax) HumiMax = FakeHumi;
                if (FakeHumi < HumiMin) HumiMin = FakeHumi;
            }
        }

        /* ---------- 7. 循环节拍 ----------
           喂狗放在延时之前，保证每轮至少喂一次。
           如果程序在某处卡死，这里就喂不到，2 秒后看门狗复位芯片。 */
        IWDG_ReloadCounter();
        Delay_ms(200);
    }
}
