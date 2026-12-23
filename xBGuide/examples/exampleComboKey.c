/**
 * @file    exampleComboKey.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   例程三：组合键（KEY1+KEY2 同时按下）识别。组合键开启 DE_OnlyClickForComb
 *          后只支持单击：按下确认即上报 Click，松开即上报 Up。
 *
 * 编译（在 xBGuide/examples 目录下执行，必须带 -DDE_OnlyClickForComb）：
 *   gcc -std=c99 -Wall -DDE_OnlyClickForComb exampleComboKey.c xBPortPc.c ../../xB_V0.0.2/xB.c -o exampleComboKey.exe
 *
 * 注意：DE_OnlyClickForComb 必须在编译 xB.c 时生效（编译选项 -D，或取消 xB.h 中该宏的注释），
 *       只在应用 .c 里 #define 不起作用，因为该宏在 xB.c 的 ucIsOnlyClick() 中被判断。
 */

#include <stdio.h>
#include <string.h>
#include "xBPortPc.h"

#define DE_EX_KEY1  (0x0001)   /*!< 按键 1 */
#define DE_EX_KEY2  (0x0002)   /*!< 按键 2 */
#define DE_EX_COMBO (0x0003)   /*!< 组合键 = KEY1 | KEY2 */

static stXBCfgTypes stExComboCfg;   /*!< 按键配置 */
static stXBTypes stExComboXB;       /*!< 按键实例 */

/**
 * @brief  应用层事件回调：演示组合键与单键的区分处理
 * @param  uxVal: 按键值
 * @param  ucEvent: 事件码
 * @param  ucClickCnt: 连击次数
 * @retval 无
 */
static void vExComboOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    unsigned long ulMs = ulXbPortPcStepGet() * 10UL;

    if(uxVal == DE_EX_COMBO){
        /* 组合键：按下即 Click、松开即 Up，没有多击、没有长按、没有 Hold */
        if(ucEvent == DE_XBEventClick){
            printf("[%6lu ms] COMBO KEY1+KEY2 click -> factory reset\n", ulMs);
        }else if(ucEvent == DE_XBEventUp){
            printf("[%6lu ms] COMBO KEY1+KEY2 up\n", ulMs);
        }
        return;
    }
    if(uxVal == DE_EX_KEY1 && ucEvent == DE_XBEventClick && ucClickCnt == 1){
        printf("[%6lu ms] KEY1 click -> mute on/off\n", ulMs);
    }
    if(uxVal == DE_EX_KEY2 && ucEvent == DE_XBEventClick && ucClickCnt == 1){
        printf("[%6lu ms] KEY2 click -> mode next\n", ulMs);
    }
}

/**
 * @brief  例程入口
 * @param  无
 * @retval 0 表示正常结束
 */
int main(void)
{
    memset(&stExComboCfg, 0, sizeof(stExComboCfg));
    stExComboCfg.ucFilterTime = 3;            /*!< 消抖 30ms */
    stExComboCfg.usLongTime = 75;             /*!< 长按 750ms（组合键不受影响） */
    stExComboCfg.ucHoldTime = 15;
    stExComboCfg.ucClickDelayTime = 20;
    stExComboCfg.ucClickCntMax = 8;
    stExComboCfg.uxCapOnlyClick = 0x0000;     /*!< 单键不配“只支持单击” */
    stExComboCfg.uxCapNoMultiClick = 0x0000;
    stExComboCfg.puxReadVal = uxXbPortPcReadRaw;
    stExComboCfg.pvEventHandler = vExComboOnEvent;

    memset(&stExComboXB, 0, sizeof(stExComboXB));
    stExComboXB.pstXBCfg = &stExComboCfg;

    vXbPortPcInit(&stExComboXB);

#ifdef DE_OnlyClickForComb
    printf("=== exampleComboKey: DE_OnlyClickForComb is DEFINED ===\n");
#else
    printf("=== exampleComboKey: DE_OnlyClickForComb is NOT defined (combo behaves as normal multi-click key) ===\n");
#endif

    printf("\n-- [1] idle --\n");
    vXbPortPcRun(0, 270);

    printf("\n-- [2] KEY1 single click --\n");
    vXbPortPcRun(DE_EX_KEY1, 12);
    vXbPortPcRun(0, 30);

    printf("\n-- [3] KEY1+KEY2 pressed at the same time (0x0003) for 10 ticks, release --\n");
    vXbPortPcRun(DE_EX_COMBO, 10);
    vXbPortPcRun(0, 30);

    printf("\n-- [4] KEY1 first, then add KEY2 -> 0x0003, release (staggered) --\n");
    vXbPortPcRun(DE_EX_KEY1, 10);
    vXbPortPcRun(DE_EX_COMBO, 10);
    vXbPortPcRun(0, 30);

    printf("\n-- [5] KEY1+KEY2 held 90 ticks (combo has no long press), release --\n");
    vXbPortPcRun(DE_EX_COMBO, 90);
    vXbPortPcRun(0, 30);

    return 0;
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
