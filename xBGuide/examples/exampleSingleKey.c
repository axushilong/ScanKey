/**
 * @file    exampleSingleKey.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   例程一：单个支持多击的按键，演示单击、双击、三击、长按、长击位掩码的识别。
 *
 * 编译（在 xBGuide/examples 目录下执行）：
 *   gcc -std=c99 -Wall exampleSingleKey.c xBPortPc.c ../../xB_V0.0.2/xB.c -o exampleSingleKey.exe
 */

#include <stdio.h>
#include <string.h>
#include "xBPortPc.h"

#define DE_EX_KEY1 (0x0001)   /*!< 按键值：只占 bit0，对应硬件上的 1 个按键 */

static stXBCfgTypes stExSingleCfg;   /*!< 按键配置 */
static stXBTypes stExSingleXB;       /*!< 按键实例 */

/**
 * @brief  把事件码翻译成便于阅读的字符串
 * @param  ucEvent: 事件码或长击位掩码
 * @param  ucClickCnt: 连击次数
 * @retval 事件名称字符串
 */
static const char * pcExEventName(uint8_t ucEvent, uint8_t ucClickCnt)
{
    if(ucClickCnt >= 2){
        return "Multi";
    }
    if(ucEvent == DE_XBEventClick){
        return "Click";
    }
    if(ucEvent == DE_XBEventLong){
        return "Long";
    }
    if(ucEvent == DE_XBEventHold){
        return "Hold";
    }
    if(ucEvent == DE_XBEventUp){
        return "Up";
    }
    if(ucEvent == DE_XBEventIdel){
        return "Idel";
    }
    return "Unknown";
}

/**
 * @brief  应用层事件回调：打印事件并给出业务含义
 * @param  uxVal: 按键值
 * @param  ucEvent: 事件码；连击次数 >= 2 时为长击位掩码
 * @param  ucClickCnt: 连击次数
 * @retval 无
 */
static void vExSingleKeyOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    unsigned long ulMs = ulXbPortPcStepGet() * 10UL;

    printf("[%6lu ms] key=0x%04X event=%-5s clickCnt=%u", ulMs, (unsigned)uxVal,
           pcExEventName(ucEvent, ucClickCnt), (unsigned)ucClickCnt);

    if(ucClickCnt >= 2){
        /* 连击次数 >= 2：ucEvent 不再表示事件码，而是“长击位掩码”，bit(N-1)=第 N 击是长击 */
        printf("  longMask=0x%02X", (unsigned)ucEvent);
        if(ucClickCnt == 2 && ucEvent == 0x00){
            printf("  => DOUBLE CLICK");
        }else if(ucClickCnt == 3 && ucEvent == 0x00){
            printf("  => TRIPLE CLICK");
        }else if(ucClickCnt == 3 && ucEvent == 0x02){
            printf("  => TRIPLE CLICK (2nd is long)");
        }
    }else if(ucEvent == DE_XBEventClick){
        printf("  => CLICK");
    }else if(ucEvent == DE_XBEventLong){
        printf("  => LONG");
    }else if(ucEvent == DE_XBEventHold){
        printf("  => HOLD");
    }else if(ucEvent == DE_XBEventUp){
        printf("  => UP");
    }else if(ucEvent == DE_XBEventIdel){
        printf("  => IDLE");
    }
    printf("\n");
}

/**
 * @brief  例程入口：依次模拟 单击、双击、三击、两击、两击、长按
 * @param  无
 * @retval 0 表示正常结束
 */
int main(void)
{
    memset(&stExSingleCfg, 0, sizeof(stExSingleCfg));
    stExSingleCfg.ucFilterTime = 3;           /*!< 消抖阈值：3 拍 */
    stExSingleCfg.usLongTime = 75;            /*!< 长按阈值：75 拍 = 750ms */
    stExSingleCfg.ucHoldTime = 15;            /*!< Hold 间隔：15 拍 = 150ms */
    stExSingleCfg.ucClickDelayTime = 20;      /*!< 多击延迟：20 拍 = 200ms */
    stExSingleCfg.ucClickCntMax = 8;          /*!< 最多 8 连击 */
    stExSingleCfg.uxCapOnlyClick = 0x0000;    /*!< 没有“只支持单击”的按键 */
    stExSingleCfg.uxCapNoMultiClick = 0x0000; /*!< 全部按键支持多击 */
    stExSingleCfg.puxReadVal = uxXbPortPcReadRaw;
    stExSingleCfg.pvEventHandler = vExSingleKeyOnEvent;

    memset(&stExSingleXB, 0, sizeof(stExSingleXB));
    stExSingleXB.pstXBCfg = &stExSingleCfg;

    vXbPortPcInit(&stExSingleXB);

    printf("=== exampleSingleKey: 1 key (0x0001) with Click/Long/Hold/Multi ===\n");

    /* 上电后先空转，等待第一次 Idel(空闲) 事件：上电约 2.57s 后出现 */
    printf("\n-- [1] power on, no key pressed for 2.7s --\n");
    vXbPortPcRun(0, 270);

    /* 单击：按下 120ms，松开 300ms -> 松开后延迟 220ms 左右上报 Click */
    printf("\n-- [2] single click: press 12 ticks, release 30 ticks --\n");
    vXbPortPcRun(DE_EX_KEY1, 12);
    vXbPortPcRun(0, 30);

    /* 双击：两次按下间隔 5 拍，远小于多击延迟 20 拍 */
    printf("\n-- [3] double click: press/rel/press, then wait --\n");
    vXbPortPcRun(DE_EX_KEY1, 10);
    vXbPortPcRun(0, 5);
    vXbPortPcRun(DE_EX_KEY1, 10);
    vXbPortPcRun(0, 30);

    /* 三击（全部短击）：回调中 event=0、clickCnt=3 */
    printf("\n-- [4] triple click (all short) --\n");
    vXbPortPcRun(DE_EX_KEY1, 10);
    vXbPortPcRun(0, 5);
    vXbPortPcRun(DE_EX_KEY1, 10);
    vXbPortPcRun(0, 5);
    vXbPortPcRun(DE_EX_KEY1, 10);
    vXbPortPcRun(0, 30);

    /* 三击，中间一击长按：回调中 event=0x02（bit1 表示第 2 击是长击）、clickCnt=3 */
    printf("\n-- [5] triple click, the 2nd press is long (90 ticks) --\n");
    vXbPortPcRun(DE_EX_KEY1, 10);
    vXbPortPcRun(0, 5);
    vXbPortPcRun(DE_EX_KEY1, 90);
    vXbPortPcRun(0, 5);
    vXbPortPcRun(DE_EX_KEY1, 10);
    vXbPortPcRun(0, 30);

    /* 单次长按：750ms 时先报 Long，松开后再等 200ms 左右报 Up */
    printf("\n-- [6] single long press: press 100 ticks, release 30 ticks --\n");
    vXbPortPcRun(DE_EX_KEY1, 100);
    vXbPortPcRun(0, 30);

    return 0;
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
