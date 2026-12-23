/**
 * @file    xBPortStm32.h
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   xB 按键模块的 STM32 HAL 移植参考端口：用 GPIO 读引脚得到按键位掩码。
 *          本文件是给实际工程抄用的模板，未参与 PC 例程编译。
 */
#ifndef __XBPORTSTM32_H__
#define __XBPORTSTM32_H__

#ifdef __cplusplus
extern "C"{
#endif

#include <stdint.h>
#include "../../xB_V0.0.2/xB.h"

extern stXBCfgTypes stXbStm32Cfg;   /*!< 按键配置 */
extern stXBTypes stXbStm32XB;       /*!< 按键实例 */

void vXbStm32Init(void);
void vXbStm32Scan10ms(void);
uxWide_t uxXbStm32ReadRaw(void);
void vXbStm32OnKeyEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt);

#ifdef __cplusplus
}
#endif

#endif

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
