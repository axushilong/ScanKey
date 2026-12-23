/**
 * @file    xBPortStm32.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   xB 按键模块的 STM32 HAL 移植参考端口实现。
 *
 * 硬件假设（按自己的原理图修改即可）：
 *   KEY1 -> PA0，KEY2 -> PA1，KEY3 -> PA2，KEY4 -> PA3，均为“按下接地、内部上拉”。
 *
 * 使用方法：
 *   1. CubeMX 中把 PA0~PA3 配成 GPIO_Input + Pull-up；
 *   2. 上电初始化阶段调用 vXbStm32Init()；
 *   3. 用 10ms 定时器中断（或主循环中的 10ms 节拍）周期调用 vXbStm32Scan10ms()；
 *   4. 在 vXbStm32OnKeyEvent() 中写自己的业务处理（或改成调用应用层函数）。
 */

#include "stm32f1xx_hal.h"
#include "xBPortStm32.h"
#include <string.h>

#define DE_XB_KEY1_BIT  (0x0001)   /*!< KEY1(PA0) 对应的位 */
#define DE_XB_KEY2_BIT  (0x0002)   /*!< KEY2(PA1) 对应的位 */
#define DE_XB_KEY3_BIT  (0x0004)   /*!< KEY3(PA2) 对应的位 */
#define DE_XB_KEY4_BIT  (0x0008)   /*!< KEY4(PA3) 对应的位 */

stXBCfgTypes stXbStm32Cfg;   /*!< 按键配置 */
stXBTypes stXbStm32XB;       /*!< 按键实例 */

/**
 * @brief  读取 4 个按键的原始状态，拼成位掩码
 * @param  无
 * @retval 按键位掩码：bit0~bit3 分别对应 KEY1~KEY4，按下为 1
 */
uxWide_t uxXbStm32ReadRaw(void)
{
    uxWide_t uxVal = 0;

    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET){
        uxVal |= DE_XB_KEY1_BIT;
    }
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_RESET){
        uxVal |= DE_XB_KEY2_BIT;
    }
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2) == GPIO_PIN_RESET){
        uxVal |= DE_XB_KEY3_BIT;
    }
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_3) == GPIO_PIN_RESET){
        uxVal |= DE_XB_KEY4_BIT;
    }
    return uxVal;
}

/**
 * @brief  应用层按键事件回调（模板，实际工程改成自己的逻辑）
 * @param  uxVal: 按键值
 * @param  ucEvent: 事件码；连击次数 >= 2 时为长击位掩码
 * @param  ucClickCnt: 连击次数
 * @retval 无
 */
void vXbStm32OnKeyEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    (void)uxVal;
    (void)ucEvent;
    (void)ucClickCnt;
    /* 示例：这里写自己的开关机、调光、模式切换等处理 */
}

/**
 * @brief  初始化 xB 按键模块
 * @param  无
 * @retval 无
 */
void vXbStm32Init(void)
{
    memset(&stXbStm32Cfg, 0, sizeof(stXbStm32Cfg));
    stXbStm32Cfg.ucFilterTime = 3;            /*!< 消抖 30ms（3 拍 + 2 拍确认） */
    stXbStm32Cfg.usLongTime = 75;             /*!< 长按 750ms */
    stXbStm32Cfg.ucHoldTime = 15;             /*!< Hold 间隔 150ms */
    stXbStm32Cfg.ucClickDelayTime = 20;       /*!< 多击间隔 200ms */
    stXbStm32Cfg.ucClickCntMax = 8;           /*!< 最多 8 连击 */
    stXbStm32Cfg.uxCapOnlyClick = 0x0000;     /*!< 没有“只支持单击”的按键 */
    stXbStm32Cfg.uxCapNoMultiClick = 0x0000;  /*!< 全部按键支持多击 */
    stXbStm32Cfg.puxReadVal = uxXbStm32ReadRaw;
    stXbStm32Cfg.pvEventHandler = vXbStm32OnKeyEvent;

    memset(&stXbStm32XB, 0, sizeof(stXbStm32XB));
    stXbStm32XB.pstXBCfg = &stXbStm32Cfg;
}

/**
 * @brief  10ms 周期扫描：每 10ms 调用一次 vXB
 * @param  无
 * @retval 无
 */
void vXbStm32Scan10ms(void)
{
    vXB(&stXbStm32XB);
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
