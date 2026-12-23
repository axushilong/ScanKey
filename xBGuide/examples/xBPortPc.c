/**
 * @file    xBPortPc.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   xB 按键模块 PC 模拟端口实现：每调用一次 vXbPortPcRun() 就按 10ms 节拍
 *          推进若干拍，并在每一拍调用一次 vXB()。
 */
#include "xBPortPc.h"

static stXBTypes * pstXbPortPcXB = 0;        /*!< 绑定的按键实例 */
static uxWide_t uxXbPortPcRaw = 0;           /*!< 当前注入的原始按键值 */
static unsigned long ulXbPortPcStep = 0;     /*!< 已推进的节拍数，每拍 10ms */

/**
 * @brief  绑定按键实例并复位模拟端口
 * @param  pstXB: 待绑定的按键实例指针
 * @retval 无
 */
void vXbPortPcInit(stXBTypes * pstXB)
{
    pstXbPortPcXB = pstXB;
    uxXbPortPcRaw = 0;
    ulXbPortPcStep = 0;
}

/**
 * @brief  设置当前原始按键值（本次设置不影响已推进的节拍）
 * @param  uxVal: 按键位掩码，0 表示无按键按下
 * @retval 无
 */
void vXbPortPcSetRaw(uxWide_t uxVal)
{
    uxXbPortPcRaw = uxVal;
}

/**
 * @brief  读原始按键值回调：注册到 stXBCfgTypes.puxReadVal
 * @param  无
 * @retval 当前注入的按键位掩码
 */
uxWide_t uxXbPortPcReadRaw(void)
{
    return uxXbPortPcRaw;
}

/**
 * @brief  以 uxVal 为按键值推进若干拍，每拍调用一次 vXB
 * @param  uxVal: 这一段时间内保持的按键位掩码
 * @param  usTicks: 推进的节拍数，每拍 10ms
 * @retval 无
 */
void vXbPortPcRun(uxWide_t uxVal, uint16_t usTicks)
{
    uint16_t usIdx;

    if(pstXbPortPcXB == 0){
        return;
    }
    for(usIdx = 0; usIdx < usTicks; usIdx++){
        uxXbPortPcRaw = uxVal;
        vXB(pstXbPortPcXB);
        ulXbPortPcStep++;
    }
}

/**
 * @brief  获取已推进的节拍数
 * @param  无
 * @retval 节拍数，乘以 10 即为毫秒数
 */
unsigned long ulXbPortPcStepGet(void)
{
    return ulXbPortPcStep;
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
