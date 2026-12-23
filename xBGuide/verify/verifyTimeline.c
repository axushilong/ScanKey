/**
 * @file    verifyTimeline.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   xB v0.0.2 事件时序验证台：以 10ms/拍 模拟按键输入，打印每一次事件回调，
 *          用于核对解读文档中的时序数据（PC 上 gcc 编译运行）。
 *
 *          编译：gcc -std=c99 -Wall verifyTimeline.c -o verifyTimeline.exe
 *          组合键宏版：gcc -std=c99 -Wall -DDE_OnlyClickForComb verifyTimeline.c -o verifyTimelineComb.exe
 */

#include <stdio.h>
#include <string.h>

static int iVrfQuietPrintf(const char * pcFmt, ...);

/* 屏蔽 xB.c 内部调试打印，保持时间线输出干净 */
#define printf iVrfQuietPrintf
#include "../../xB_V0.0.2/xB.c"
#undef printf

static int iVrfQuietPrintf(const char * pcFmt, ...)
{
    (void)pcFmt;
    return 0;
}

static uxWide_t uxVrfRawKey = 0;      /*!< 模拟的原始按键值 */
static unsigned long ulVrfStep = 0;   /*!< 当前扫描拍号，每拍 10ms */
static stXBCfgTypes stVrfCfg;         /*!< 按键配置 */
static stXBTypes stVrfXB;             /*!< 按键实例 */

/**
 * @brief  读原始按键值回调（返回模拟键值）
 * @param  无
 * @retval 当前模拟的按键位掩码
 */
static uxWide_t uxVrfReadRaw(void)
{
    return uxVrfRawKey;
}

/**
 * @brief  事件回调：打印事件发生时的拍号与参数
 * @param  uxVal: 上报的按键值
 * @param  ucEvent: 事件码
 * @param  ucClickCnt: 连击次数
 * @retval 无
 */
static void vVrfOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    fprintf(stdout, "  [step %4lu] EVENT keyVal=0x%04X event=%u clickCnt=%u\n",
            ulVrfStep, (unsigned)uxVal, (unsigned)ucEvent, (unsigned)ucClickCnt);
}

/**
 * @brief  初始化一个测试场景
 * @param  pcName: 场景名称
 * @param  ucFilterTime~uxCapNoMultiClick: 配置参数
 * @retval 无
 */
static void vVrfInit(const char * pcName, uint8_t ucFilterTime, uint8_t ucLongTime, uint8_t ucHoldTime,
                     uint8_t ucClickDelayTime, uint8_t ucClickCntMax,
                     uxWide_t uxCapOnlyClick, uxWide_t uxCapNoMultiClick)
{
    memset(&stVrfCfg, 0, sizeof(stVrfCfg));
    stVrfCfg.ucFilterTime = ucFilterTime;
    stVrfCfg.usLongTime = ucLongTime;
    stVrfCfg.ucHoldTime = ucHoldTime;
    stVrfCfg.ucClickDelayTime = ucClickDelayTime;
    stVrfCfg.ucClickCntMax = ucClickCntMax;
    stVrfCfg.uxCapOnlyClick = uxCapOnlyClick;
    stVrfCfg.uxCapNoMultiClick = uxCapNoMultiClick;
    stVrfCfg.puxReadVal = uxVrfReadRaw;
    stVrfCfg.pvEventHandler = vVrfOnEvent;

    memset(&stVrfXB, 0, sizeof(stVrfXB));
    stVrfXB.pstXBCfg = &stVrfCfg;

    uxVrfRawKey = 0;
    ulVrfStep = 0;
    fprintf(stdout, "\n===== %s =====\n", pcName);
}

/**
 * @brief  保持某个键值若干拍
 * @param  uxKey: 按键位掩码
 * @param  usTicks: 持续的扫描拍数
 * @retval 无
 */
static void vVrfTick(uxWide_t uxKey, uint16_t usTicks)
{
    uint16_t usIdx;

    for(usIdx = 0; usIdx < usTicks; usIdx++){
        uxVrfRawKey = uxKey;
        vXB(&stVrfXB);
        ulVrfStep++;
    }
}

/**
 * @brief  场景 A：默认配置下的支持多击按键（0x0001）
 * @retval 无
 */
static void vVrfSceneDefaultMulti(void)
{
    vVrfInit("Scene A: default cfg, multi-click key 0x0001", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- A1: single short click: press 15 ticks, release 40 ticks --\n");
    vVrfTick(0x0001, 15);
    vVrfTick(0, 40);
    fprintf(stdout, "-- A2: double click: press 10, release 5, press 10, release 40 --\n");
    vVrfTick(0x0001, 10);
    vVrfTick(0, 5);
    vVrfTick(0x0001, 10);
    vVrfTick(0, 40);
    fprintf(stdout, "-- A3: triple click, 2nd is long: press10, rel5, press90, rel5, press10, rel40 --\n");
    vVrfTick(0x0001, 10);
    vVrfTick(0, 5);
    vVrfTick(0x0001, 90);
    vVrfTick(0, 5);
    vVrfTick(0x0001, 10);
    vVrfTick(0, 40);
    fprintf(stdout, "-- A4: single long press: press 100, release 40 --\n");
    vVrfTick(0x0001, 100);
    vVrfTick(0, 40);
    fprintf(stdout, "-- A5: 8 clicks (max): press5/rel5 x8, release 40 --\n");
    {
        uint8_t ucIdx;
        for(ucIdx = 0; ucIdx < 8; ucIdx++){
            vVrfTick(0x0001, 5);
            vVrfTick(0, 5);
        }
    }
    vVrfTick(0, 40);
}

/**
 * @brief  场景 B：不支持多击的按键（0x0002）：单击/长按/Hold
 * @retval 无
 */
static void vVrfSceneNoMulti(void)
{
    vVrfInit("Scene B: no-multi-click key 0x0002", 3, 75, 15, 20, 8, 0x0000, 0x0002);
    vVrfTick(0, 300);
    fprintf(stdout, "-- B1: short press 20, release 30 --\n");
    vVrfTick(0x0002, 20);
    vVrfTick(0, 30);
    fprintf(stdout, "-- B2: long hold 130, release 30 --\n");
    vVrfTick(0x0002, 130);
    vVrfTick(0, 30);
}

/**
 * @brief  场景 C：只支持单击的按键（0x0004）：按下即 Click、松开即 Up
 * @retval 无
 */
static void vVrfSceneOnlyClick(void)
{
    vVrfInit("Scene C: only-click key 0x0004", 3, 75, 15, 20, 8, 0x0004, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- C1: press 15, release 25 --\n");
    vVrfTick(0x0004, 15);
    vVrfTick(0, 25);
}

/**
 * @brief  场景 D：组合键 0x0005 (0x0001|0x0004)，受 DE_OnlyClickForComb 影响
 * @retval 无
 */
static void vVrfSceneCombo(void)
{
    vVrfInit("Scene D: combo key 0x0005 = 0x0001|0x0004", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- D1: combo held together 15, release 30 --\n");
    vVrfTick(0x0005, 15);
    vVrfTick(0, 30);
    fprintf(stdout, "-- D2: combo long press 100, release 30 --\n");
    vVrfTick(0x0005, 100);
    vVrfTick(0, 30);
    fprintf(stdout, "-- D3: key 0x0001 first then 0x0005 (staggered press) --\n");
    vVrfTick(0x0001, 10);
    vVrfTick(0x0005, 10);
    vVrfTick(0, 30);
}

/**
 * @brief  场景 E：滑键（0x0001 按住期间变为 0x0003，再松开）
 * @retval 无
 */
static void vVrfSceneSlide(void)
{
    vVrfInit("Scene E: slide 0x0001 -> 0x0003 -> release", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- E1: press 0x0001 for 20 ticks, then 0x0003 for 20 ticks, release 30 --\n");
    vVrfTick(0x0001, 20);
    vVrfTick(0x0003, 20);
    vVrfTick(0, 30);
    fprintf(stdout, "-- E2: press 0x0001 for 20 ticks, then 0x0002 for 20 ticks, release 30 --\n");
    vVrfTick(0x0001, 20);
    vVrfTick(0x0002, 20);
    vVrfTick(0, 30);
}

/**
 * @brief  场景 F：上电后一直无按键，观察第一次 Idel 事件拍号
 * @retval 无
 */
static void vVrfScenePowerOnIdle(void)
{
    vVrfInit("Scene F: power on, no key pressed, observe first Idel", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    fprintf(stdout, "-- F1: idle 300 ticks from reset --\n");
    vVrfTick(0, 300);
}

int main(void)
{
#ifdef DE_OnlyClickForComb
    fprintf(stdout, "DE_OnlyClickForComb is DEFINED\n");
#else
    fprintf(stdout, "DE_OnlyClickForComb is NOT defined\n");
#endif
    vVrfSceneDefaultMulti();
    vVrfSceneNoMulti();
    vVrfSceneOnlyClick();
    vVrfSceneCombo();
    vVrfSceneSlide();
    vVrfScenePowerOnIdle();
    return 0;
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
