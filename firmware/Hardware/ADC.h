#ifndef __ADC_H
#define __ADC_H

#include <stdint.h>

void MyADC_Init(void);
uint16_t ADC_Read(uint8_t ADC_Channel);

#endif
