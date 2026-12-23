/**
 * @file    exampleAppliance.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   例程四：综合应用场景——模拟“台灯控制面板”的两个按键 + 一个组合键。
 *          KEY_PWR(0x0001)：单击开关机；长按进入调光；按住期间 Hold 连续加亮度；长按松开保存。
 *          KEY_FN (0x0002)：单击切换模式；双击切换闪烁；三击（全短击）恢复默认。
 *          KEY_PWR+KEY_FN(0x0003)：组合键，按下即恢复出厂（需开宏 DE_OnlyClickForComb）。
 *
 * 编译（在 xBGuide/examples 目录下执行，必须带 -DDE_OnlyClickForComb）：
 *   gcc -std=c99 -Wall -DDE_OnlyClickForComb exampleAppliance.c xBPortPc.c ../../xB_V0.0.2/xB.c -o exampleAppliance.exe
 */

#include <stdio.h>
#include <string.h>
#include "xBPortPc.h"

#define DE_APP_KEY_PWR  (0x0001)   /*!< 电源/调光键 */
#define DE_APP_KEY_FN   (0x0002)   /*!< 功能键 */
#define DE_APP_COMBO    (0x0003)   /*!< 组合键 = KEY_PWR | KEY_FN */
#define DE_APP_BRIGHT_DEF   (50)   /*!< 默认亮度 */
#define DE_APP_BRIGHT_MAX   (100)  /*!< 最大亮度 */
#define DE_APP_BRIGHT_STEP  (5)    /*!< 每次 Hold 的步进 */

static stXBCfgTypes stExAppCfg;        /*!< 按键配置 */
static stXBTypes stExAppXB;            /*!< 按键实例 */
static uint8_t ucExAppPower = 0;       /*!< 电源：0=关机，1=开机 */
static uint8_t ucExAppBright = DE_APP_BRIGHT_DEF;  /*!< 亮度：0~100 */
static uint8_t ucExAppMode = 1;        /*!< 模式：1~3 */
static uint8_t ucExAppBlink = 0;       /*!< 闪烁：0=关，1=开 */

/**
 * @brief  打印当前设备状态
 * @param  ulMs: 当前时间，单位 ms
 * @param  pcTag: 本次动作标签
 * @retval 无
 */
static void vExAppPrintState(unsigned long ulMs, const char * pcTag)
{
    printf("[%6lu ms] %-30s power=%u bright=%3u mode=%u blink=%u\n",
           ulMs, pcTag, (unsigned)ucExAppPower, (unsigned)ucExAppBright,
           (unsigned)ucExAppMode, (unsigned)ucExAppBlink);
}

/**
 * @brief  恢复到默认状态
 * @param  无
 * @retval 无
 */
static void vExAppRestoreDefault(void)
{
    ucExAppBright = DE_APP_BRIGHT_DEF;
    ucExAppMode = 1;
    ucExAppBlink = 0;
}

/**
 * @brief  应用层事件回调：把按键事件翻译成业务动作
 * @param  uxVal: 按键值
 * @param  ucEvent: 事件码；连击次数 >= 2 时为长击位掩码
 * @param  ucClickCnt: 连击次数
 * @retval 无
 */
static void vExApplianceOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    unsigned long ulMs = ulXbPortPcStepGet() * 10UL;

    /* 1. 组合键优先处理：开启 DE_OnlyClickForComb 后只会上报 Click/Up */
    if(uxVal == DE_APP_COMBO){
        if(ucEvent == DE_XBEventClick){
            vExAppRestoreDefault();
            ucExAppPower = 0;
            vExAppPrintState(ulMs, "COMBO -> factory reset");
        }
        return;
    }

    /* 2. KEY_PWR：配置为不支持多击，只有 Click/Long/Hold/Up 四种事件 */
    if(uxVal == DE_APP_KEY_PWR){
        if(ucEvent == DE_XBEventClick){
            ucExAppPower = (uint8_t)(ucExAppPower == 0 ? 1 : 0);
            vExAppPrintState(ulMs, "PWR click -> toggle power");
        }else if(ucEvent == DE_XBEventLong){
            printf("[%6lu ms] %-30s\n", ulMs, "PWR long  -> enter dimming");
        }else if(ucEvent == DE_XBEventHold){
            if(ucExAppPower == 1){
                if(ucExAppBright + DE_APP_BRIGHT_STEP <= DE_APP_BRIGHT_MAX){
                    ucExAppBright = (uint8_t)(ucExAppBright + DE_APP_BRIGHT_STEP);
                }
                vExAppPrintState(ulMs, "PWR hold  -> bright +5");
            }
        }else if(ucEvent == DE_XBEventUp){
            vExAppPrintState(ulMs, "PWR up    -> save bright");
        }
        return;
    }

    /* 3. KEY_FN：支持多击。连击次数 >= 2 时 ucEvent 是长击位掩码，不是事件码 */
    if(uxVal == DE_APP_KEY_FN){
        if(ucClickCnt >= 2){
            if(ucClickCnt == 2 && ucEvent == 0x00){
                ucExAppBlink = (uint8_t)(ucExAppBlink == 0 ? 1 : 0);
                vExAppPrintState(ulMs, "FN double -> blink toggle");
            }else if(ucClickCnt == 3 && ucEvent == 0x00){
                vExAppRestoreDefault();
                vExAppPrintState(ulMs, "FN triple -> restore default");
            }else{
                printf("[%6lu ms] %-30s clicks=%u mask=0x%02X\n", ulMs,
                       "FN multi -> ignored", (unsigned)ucClickCnt, (unsigned)ucEvent);
            }
        }else if(ucEvent == DE_XBEventClick){
            ucExAppMode = (uint8_t)(ucExAppMode >= 3 ? 1 : ucExAppMode + 1);
            vExAppPrintState(ulMs, "FN click  -> mode next");
        }
        return;
    }
}

/**
 * @brief  模拟按下按键 usTicks 拍再松开 usTicks 拍
 * @param  uxKey: 按键值
 * @param  usPressTicks: 按住拍数
 * @param  usReleaseTicks: 松开拍数
 * @retval 无
 */
static void vExAppTap(uxWide_t uxKey, uint16_t usPressTicks, uint16_t usReleaseTicks)
{
    vXbPortPcRun(uxKey, usPressTicks);
    vXbPortPcRun(0, usReleaseTicks);
}

/**
 * @brief  例程入口
 * @param  无
 * @retval 0 表示正常结束
 */
int main(void)
{
    memset(&stExAppCfg, 0, sizeof(stExAppCfg));
    stExAppCfg.ucFilterTime = 3;            /*!< 消抖 30ms */
    stExAppCfg.usLongTime = 60;             /*!< 长按 600ms */
    stExAppCfg.ucHoldTime = 10;             /*!< Hold 间隔 100ms */
    stExAppCfg.ucClickDelayTime = 20;       /*!< 多击延迟 200ms */
    stExAppCfg.ucClickCntMax = 8;           /*!< 最多 8 连击 */
    stExAppCfg.uxCapOnlyClick = 0x0000;
    stExAppCfg.uxCapNoMultiClick = DE_APP_KEY_PWR;  /*!< 只有 KEY_PWR 不支持多击 */
    stExAppCfg.puxReadVal = uxXbPortPcReadRaw;
    stExAppCfg.pvEventHandler = vExApplianceOnEvent;

    memset(&stExAppXB, 0, sizeof(stExAppXB));
    stExAppXB.pstXBCfg = &stExAppCfg;

    vXbPortPcInit(&stExAppXB);

    printf("=== exampleAppliance: lamp panel demo (KEY_PWR + KEY_FN + COMBO) ===\n");

    printf("\n-- [1] idle --\n");
    vXbPortPcRun(0, 270);

    printf("\n-- [2] KEY_PWR click -> power on --\n");
    vExAppTap(DE_APP_KEY_PWR, 12, 20);

    printf("\n-- [3] KEY_PWR hold 110 ticks -> dimming (Hold every 100ms), release saves --\n");
    vExAppTap(DE_APP_KEY_PWR, 110, 20);

    printf("\n-- [4] KEY_FN click -> mode next --\n");
    vExAppTap(DE_APP_KEY_FN, 10, 30);

    printf("\n-- [5] KEY_FN double click -> blink toggle --\n");
    vExAppTap(DE_APP_KEY_FN, 10, 5);
    vExAppTap(DE_APP_KEY_FN, 10, 30);

    printf("\n-- [6] KEY_FN triple click -> restore default (bright/mode/blink) --\n");
    vExAppTap(DE_APP_KEY_FN, 10, 5);
    vExAppTap(DE_APP_KEY_FN, 10, 5);
    vExAppTap(DE_APP_KEY_FN, 10, 30);

    printf("\n-- [7] KEY_FN triple click with 2nd press long -> ignored (mask=0x02) --\n");
    vExAppTap(DE_APP_KEY_FN, 10, 5);
    vExAppTap(DE_APP_KEY_FN, 90, 5);
    vExAppTap(DE_APP_KEY_FN, 10, 30);

    printf("\n-- [8] COMBO KEY_PWR+KEY_FN -> factory reset --\n");
    vExAppTap(DE_APP_COMBO, 10, 20);

    printf("\n-- [9] KEY_PWR click -> power on again --\n");
    vExAppTap(DE_APP_KEY_PWR, 12, 20);

    printf("\n-- [10] KEY_PWR click -> power off --\n");
    vExAppTap(DE_APP_KEY_PWR, 12, 20);

    return 0;
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
