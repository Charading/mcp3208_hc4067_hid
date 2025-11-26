#ifndef CONFIG_H
#define CONFIG_H

#include "hardware/gpio.h"

// LED configuration
#define LED_PIN 22 // GP22
#define LED_COUNT 8

// Enable/disable periodic ADC scan printing (1 = enabled, 0 = disabled)
#ifndef ADC_PRINT_ENABLED
#define ADC_PRINT_ENABLED 0
#endif

#endif // CONFIG_H
