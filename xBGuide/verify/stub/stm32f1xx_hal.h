/**
 * @file    stm32f1xx_hal.h
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   仅用于 PC 上对 xBPortStm32.c 做语法检查的 HAL 桩文件（不属于交付教程内容）。
 */
#ifndef __STM32F1XX_HAL_H
#define __STM32F1XX_HAL_H

#include <stdint.h>

typedef struct {
    uint32_t uiStubId;
} GPIO_TypeDef;

typedef enum {
    GPIO_PIN_RESET = 0,
    GPIO_PIN_SET
} GPIO_PinState;

#define GPIO_PIN_0 ((uint16_t)0x0001)
#define GPIO_PIN_1 ((uint16_t)0x0002)
#define GPIO_PIN_2 ((uint16_t)0x0004)
#define GPIO_PIN_3 ((uint16_t)0x0008)

extern GPIO_TypeDef stStubGpioA;
#define GPIOA (&stStubGpioA)

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef * pstGpio, uint16_t usPin);

#endif

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
