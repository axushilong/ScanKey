/**
 * @file    myFirstKey.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   新手指南配套程序：一个按键 KEY1(0x0001) 实现 单击翻转 LED、双击切换模式、长按 1 秒复位。
 *
 * 编译（在 xBGuide/examples 目录下执行）：
 *   gcc -std=c99 -Wall myFirstKey.c xBPortPc.c ../../xB_V0.0.2/xB.c -o myFirstKey.exe
 * 运行：
 *   myFirstKey.exe
 */

#include <stdio.h>
#include <string.h>
#include "xBPortPc.h"

#define DE_MY_KEY1 (0x0001)   /*!< 按键 1：占 bit0 */

static stXBCfgTypes stMyCfg;  /*!< 按键配置 */
static stXBTypes stMyXB;      /*!< 按键实例 */
static uint8_t ucMyLed = 0;   /*!< LED 状态：0=灭，1=亮 */
static uint8_t ucMyMode = 1;  /*!< 模式：1~3 */

/**
 * @brief  打印当前状态
 * @param  pcAction: 本次动作名称
 * @retval 无
 */
static void vMyShowState(const char * pcAction)
{
    printf("[%6lu ms] %-14s LED=%u  mode=%u\n",
           ulXbPortPcStepGet() * 10UL, pcAction, (unsigned)ucMyLed, (unsigned)ucMyMode);
}

/**
 * @brief  按键事件回调：所有业务都在这里分发
 * @param  uxVal: 按键值
 * @param  ucEvent: 事件码；连击次数 >= 2 时为长击位掩码
 * @param  ucClickCnt: 连击次数
 * @retval 无
 */
static void vMyOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    if(uxVal != DE_MY_KEY1){    /* 不是 KEY1 的事件，不处理 */
        return;
    }

    if(ucClickCnt >= 2){        /* 多击：ucEvent 是长击位掩码 */
        if(ucClickCnt == 2 && ucEvent == 0x00){        /* 双击（两击都是短击） */
            ucMyMode = (uint8_t)(ucMyMode >= 3 ? 1 : ucMyMode + 1);
            vMyShowState("double click");
        }
        return;
    }

    if(ucEvent == DE_XBEventClick){         /* 单击 */
        ucMyLed = (uint8_t)(ucMyLed == 0 ? 1 : 0);
        vMyShowState("click");
    }else if(ucEvent == DE_XBEventLong){    /* 长按 1 秒 */
        ucMyLed = 0;
        ucMyMode = 1;
        vMyShowState("long -> reset");
    }
    /* DE_XBEventUp / DE_XBEventHold / DE_XBEventIdel 本程序不处理 */
}

/**
 * @brief  程序入口
 * @param  无
 * @retval 0 表示正常结束
 */
int main(void)
{
    memset(&stMyCfg, 0, sizeof(stMyCfg));
    stMyCfg.ucFilterTime = 3;            /*!< 消抖阈值 3 拍（30ms） */
    stMyCfg.usLongTime = 100;            /*!< 长按阈值 100 拍（1 秒） */
    stMyCfg.ucHoldTime = 15;
    stMyCfg.ucClickDelayTime = 20;       /*!< 多击延迟 20 拍（200ms） */
    stMyCfg.ucClickCntMax = 8;
    stMyCfg.uxCapOnlyClick = 0x0000;
    stMyCfg.uxCapNoMultiClick = 0x0000;
    stMyCfg.puxReadVal = uxXbPortPcReadRaw;
    stMyCfg.pvEventHandler = vMyOnEvent;

    memset(&stMyXB, 0, sizeof(stMyXB));
    stMyXB.pstXBCfg = &stMyCfg;

    vXbPortPcInit(&stMyXB);

    printf("=== myFirstKey: 1 key (0x0001) ===\n");

    printf("-- [1] single click --\n");
    vXbPortPcRun(DE_MY_KEY1, 10);        /* 按下 100ms */
    vXbPortPcRun(0, 30);                 /* 松开 300ms */

    printf("-- [2] double click --\n");
    vXbPortPcRun(DE_MY_KEY1, 10);
    vXbPortPcRun(0, 5);                  /* 两次按下之间只松 50ms */
    vXbPortPcRun(DE_MY_KEY1, 10);
    vXbPortPcRun(0, 30);

    printf("-- [3] long press 1.1s --\n");
    vXbPortPcRun(DE_MY_KEY1, 110);
    vXbPortPcRun(0, 30);

    return 0;
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
