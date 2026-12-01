#include "stm32f10x.h"                  // Device header
#include "Delay.h"
#include "OLED.h"
#include "LED.h"

int main(void)
{
	Delay_Init();
	Delay_ms(100);      /* SSD1306 上电稳定时间，缺这段可能初始化失败导致黑屏 */
	OLED_Init();
	LED_Init();

	OLED_ShowString(1, 1, "B1 OK");
	OLED_ShowString(2, 1, "Delay / LED");

	while (1)
	{
		LED_Toggle();
		Delay_ms(500);      /* 500ms 翻转一次 = 1 秒一个明暗周期 */
	}
}
