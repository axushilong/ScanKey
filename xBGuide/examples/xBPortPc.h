/**
 * @file    xBPortPc.h
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   xB 按键模块 PC 模拟端口：用软件注入的按键值代替 GPIO 读取，
 *          便于在电脑上直接编译、运行和观察 xB 的事件输出。
 */
#ifndef __XBPORTPC_H__
#define __XBPORTPC_H__

#ifdef __cplusplus
extern "C"{
#endif

#include <stdint.h>
#include "../../xB_V0.0.2/xB.h"

void vXbPortPcInit(stXBTypes * pstXB);
void vXbPortPcSetRaw(uxWide_t uxVal);
uxWide_t uxXbPortPcReadRaw(void);
void vXbPortPcRun(uxWide_t uxVal, uint16_t usTicks);
unsigned long ulXbPortPcStepGet(void);

#ifdef __cplusplus
}
#endif

#endif

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
