/**
 * @file    exampleHoldRepeat.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   例程二：不支持多击的两个按键，长按后 Hold 周期连发（模拟亮度加/减键）。
 *
 * 编译（在 xBGuide/examples 目录下执行）：
 *   gcc -std=c99 -Wall exampleHoldRepeat.c xBPortPc.c ../../xB_V0.0.2/xB.c -o exampleHoldRepeat.exe
 */

#include <stdio.h>
#include <string.h>
#include "xBPortPc.h"

#define DE_EX_KEY_UP   (0x0001)   /*!< 亮度加键 */
#define DE_EX_KEY_DOWN (0x0002)   /*!< 亮度减键 */
#define DE_EX_BRIGHT_MAX (100)    /*!< 亮度上限 */
#define DE_EX_BRIGHT_STEP (5)     /*!< 每次 Hold 的亮度步进 */

static stXBCfgTypes stExHoldCfg;   /*!< 按键配置 */
static stXBTypes stExHoldXB;       /*!< 按键实例 */
static uint8_t ucExHoldPower = 0;  /*!< 电源状态：0=关机，1=开机 */
static uint8_t ucExHoldBright = 50;/*!< 当前亮度：0~100 */

/**
 * @brief  应用层事件回调：处理单击、长按、Hold 连发、长按松开
 * @param  uxVal: 按键值
 * @param  ucEvent: 事件码
 * @param  ucClickCnt: 连击次数（不支持多击的按键，Click/Long 时为 1，Hold/Up 时为 0，本示例不使用）
 * @retval 无
 */
static void vExHoldOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    unsigned long ulMs = ulXbPortPcStepGet() * 10UL;

    (void)ucClickCnt;

    if(ucEvent == DE_XBEventClick){
        /* 不支持多击的按键：短按的 Click 在“松手”那一刻上报 */
        if(uxVal == DE_EX_KEY_UP){
            ucExHoldPower = (uint8_t)(ucExHoldPower == 0 ? 1 : 0);
            printf("[%6lu ms] KEY_UP   click -> power=%u\n", ulMs, (unsigned)ucExHoldPower);
        }else if(uxVal == DE_EX_KEY_DOWN){
            printf("[%6lu ms] KEY_DOWN click -> power=%u (no other action here)\n", ulMs, (unsigned)ucExHoldPower);
        }
    }else if(ucEvent == DE_XBEventLong){
        /* 按住达到长按阈值（600ms）时上报一次，用来提示“进入连续调节” */
        printf("[%6lu ms] key=0x%04X long  -> start repeat adjust\n", ulMs, (unsigned)uxVal);
    }else if(ucEvent == DE_XBEventHold){
        /* 长按之后每隔 ucHoldTime（100ms）上报一次 Hold，用来做连发 */
        if(uxVal == DE_EX_KEY_UP){
            if(ucExHoldBright + DE_EX_BRIGHT_STEP <= DE_EX_BRIGHT_MAX){
                ucExHoldBright = (uint8_t)(ucExHoldBright + DE_EX_BRIGHT_STEP);
            }
        }else if(uxVal == DE_EX_KEY_DOWN){
            if(ucExHoldBright >= DE_EX_BRIGHT_STEP){
                ucExHoldBright = (uint8_t)(ucExHoldBright - DE_EX_BRIGHT_STEP);
            }
        }
        printf("[%6lu ms] key=0x%04X hold  -> brightness=%u\n", ulMs, (unsigned)uxVal, (unsigned)ucExHoldBright);
    }else if(ucEvent == DE_XBEventUp){
        /* 长按后松手上报 Up，用来做“松开后保存” */
        printf("[%6lu ms] key=0x%04X up    -> stop adjust, save brightness=%u\n", ulMs, (unsigned)uxVal, (unsigned)ucExHoldBright);
    }
    /* DE_XBEventIdel(空闲) 本示例不处理 */
}

/**
 * @brief  例程入口
 * @param  无
 * @retval 0 表示正常结束
 */
int main(void)
{
    memset(&stExHoldCfg, 0, sizeof(stExHoldCfg));
    stExHoldCfg.ucFilterTime = 3;             /*!< 消抖 30ms */
    stExHoldCfg.usLongTime = 60;              /*!< 长按 600ms */
    stExHoldCfg.ucHoldTime = 10;              /*!< Hold 间隔 100ms */
    stExHoldCfg.ucClickDelayTime = 20;        /*!< 本组按键不支持多击，此参数不生效 */
    stExHoldCfg.ucClickCntMax = 8;
    stExHoldCfg.uxCapOnlyClick = 0x0000;
    stExHoldCfg.uxCapNoMultiClick = 0x0003;   /*!< bit0、bit1 两个按键都不支持多击 */
    stExHoldCfg.puxReadVal = uxXbPortPcReadRaw;
    stExHoldCfg.pvEventHandler = vExHoldOnEvent;

    memset(&stExHoldXB, 0, sizeof(stExHoldXB));
    stExHoldXB.pstXBCfg = &stExHoldCfg;

    vXbPortPcInit(&stExHoldXB);

    printf("=== exampleHoldRepeat: 2 keys, no multi-click, Hold repeats every 100ms ===\n");

    printf("\n-- [1] idle --\n");
    vXbPortPcRun(0, 270);

    printf("\n-- [2] KEY_UP short click: toggle power --\n");
    vXbPortPcRun(DE_EX_KEY_UP, 12);
    vXbPortPcRun(0, 20);

    printf("\n-- [3] KEY_UP hold 120 ticks: Long at 600ms, then Hold every 100ms, Up on release --\n");
    vXbPortPcRun(DE_EX_KEY_UP, 120);
    vXbPortPcRun(0, 20);

    printf("\n-- [4] KEY_DOWN hold 70 ticks: brightness down, Up on release --\n");
    vXbPortPcRun(DE_EX_KEY_DOWN, 70);
    vXbPortPcRun(0, 20);

    printf("\n-- [5] KEY_UP short click again: toggle power --\n");
    vXbPortPcRun(DE_EX_KEY_UP, 12);
    vXbPortPcRun(0, 20);

    return 0;
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
