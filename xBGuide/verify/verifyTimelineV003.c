/**
 * @file    verifyTimelineV003.c
 * @author  axushilong@163.com
 * @version v1.0.0
 * @date    2026.12.22
 * @brief   xB v0.0.3 回归验证台：在 v0.0.2 验证台基础上增加参数钳制场景（Scene G）与边界/极限场景（Scene H），
 *          用于核对 v0.0.3 的修复结果、参数钳制/边界行为，以及正常场景的回归一致性（PC 上 gcc 编译运行）。
 *
 *          编译：gcc -std=c99 -Wall verifyTimelineV003.c -o verifyTimelineV003.exe
 *          组合键宏版：gcc -std=c99 -Wall -DDE_OnlyClickForComb verifyTimelineV003.c -o verifyTimelineV003Comb.exe
 */

#include <stdio.h>
#include <string.h>

static int iVrfQuietPrintf(const char * pcFmt, ...);

/* 屏蔽 xB.c 内部调试打印，保持时间线输出干净 */
#define printf iVrfQuietPrintf
#include "../../xB_V0.0.3/xB.c"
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
static void vVrfTick(uxWide_t uxKey, uint32_t uiTicks)
{
    uint32_t uiIdx;

    for(uiIdx = 0; uiIdx < uiTicks; uiIdx++){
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


/**
 * @brief  场景 G：配置参数越界钳制验证（v0.0.3 新增行为）
 * @param  无
 * @retval 无
 */
static void vVrfSceneParamClamp(void)
{
    uint8_t ucIdx;

    /* G1: ucClickCntMax=0 -> 钳制为 2；双击第 2 击松手确认时立即上报 Multi(cnt=2) */
    vVrfInit("Scene G1: ucClickCntMax=0 (clamp to 2), double click", 3, 75, 15, 20, 0, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- G1: double click: press10, rel5, press10, rel40 --\n");
    vVrfTick(0x0001, 10);
    vVrfTick(0, 5);
    vVrfTick(0x0001, 10);
    vVrfTick(0, 40);

    /* G2: ucClickCntMax=1 -> 钳制为 2，结果同 G1 */
    vVrfInit("Scene G2: ucClickCntMax=1 (clamp to 2), double click", 3, 75, 15, 20, 1, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- G2: double click: press10, rel5, press10, rel40 --\n");
    vVrfTick(0x0001, 10);
    vVrfTick(0, 5);
    vVrfTick(0x0001, 10);
    vVrfTick(0, 40);

    /* G3: ucClickCntMax=9 -> 钳制为 8；第 8 击松手确认时立即上报 Multi(cnt=8) */
    vVrfInit("Scene G3: ucClickCntMax=9 (clamp to 8), 8 clicks", 3, 75, 15, 20, 9, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- G3: 8 clicks: press5/rel5 x8, rel40 --\n");
    for(ucIdx = 0; ucIdx < 8; ucIdx++){
        vVrfTick(0x0001, 5);
        vVrfTick(0, 5);
    }
    vVrfTick(0, 40);

    /* G4: ucClickDelayTime=255 -> 钳制为 253；单击在松手首拍后 255 拍上报 Click（不再被 Idel 抢先清掉） */
    vVrfInit("Scene G4: ucClickDelayTime=255 (clamp to 253), single click", 3, 75, 15, 255, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- G4: single click: press10, rel300 --\n");
    vVrfTick(0x0001, 10);
    vVrfTick(0, 300);

    /* G5: ucHoldTime=0 -> 钳制为 1；NoMultiClick 键长按后每拍一次 Hold */
    vVrfInit("Scene G5: ucHoldTime=0 (clamp to 1), NoMultiClick key 0x0002", 3, 60, 0, 20, 8, 0x0000, 0x0002);
    vVrfTick(0, 300);
    fprintf(stdout, "-- G5: press 70 ticks, release 10 ticks --\n");
    vVrfTick(0x0002, 70);
    vVrfTick(0, 10);
}


/**
 * @brief  场景 H：v0.0.3 边界配置与极限输入验证
 * @retval 无
 */
static void vVrfSceneEdgeCases(void)
{
    uint8_t ucIdx;

    /* H1: 合法下限配置 filter=0, long=2, hold=1, delay=0, max=2（多击键 0x0001） */
    vVrfInit("Scene H1: min config (filter0 long2 hold1 delay0 max2)", 0, 2, 1, 0, 2, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- H1a: single click: press5 rel20 --\n");
    vVrfTick(0x0001, 5);
    vVrfTick(0, 20);
    fprintf(stdout, "-- H1b: double click: press3 rel3 press3 rel20 --\n");
    vVrfTick(0x0001, 3);
    vVrfTick(0, 3);
    vVrfTick(0x0001, 3);
    vVrfTick(0, 20);
    fprintf(stdout, "-- H1c: long press: press20 rel20 --\n");
    vVrfTick(0x0001, 20);
    vVrfTick(0, 20);

    /* H2: NoMultiClick 键 0x0002, filter=0, long=2, hold=1：Long 之后每拍一次 Hold */
    vVrfInit("Scene H2: NoMultiClick key, filter0 long2 hold1", 0, 2, 1, 20, 8, 0x0000, 0x0002);
    vVrfTick(0, 300);
    fprintf(stdout, "-- H2: press10 rel20 --\n");
    vVrfTick(0x0002, 10);
    vVrfTick(0, 20);

    /* H3: ucClickCntMax=2（合法下限）三击：第 2 击即满击上报，第 3 击成为新一串 */
    vVrfInit("Scene H3: ucClickCntMax=2, triple click", 3, 75, 15, 20, 2, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- H3: press10 rel5 x3, rel40 --\n");
    for(ucIdx = 0; ucIdx < 3; ucIdx++){
        vVrfTick(0x0001, 10);
        vVrfTick(0, 5);
    }
    vVrfTick(0, 40);

    /* H4: 滑动三连 0x0001 -> 0x0003 -> 0x0001 -> 松开 */
    vVrfInit("Scene H4: slide 0x0001 -> 0x0003 -> 0x0001 -> release", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- H4: press 0x0001 15, 0x0003 15, 0x0001 15, release 30 --\n");
    vVrfTick(0x0001, 15);
    vVrfTick(0x0003, 15);
    vVrfTick(0x0001, 15);
    vVrfTick(0, 30);

    /* H5: 组合键松开一个键 0x0003 -> 0x0001 -> 0 */
    vVrfInit("Scene H5: 0x0003 -> 0x0001 -> release", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- H5: press 0x0003 10, 0x0001 10, release 30 --\n");
    vVrfTick(0x0003, 10);
    vVrfTick(0x0001, 10);
    vVrfTick(0, 30);

    /* H6: 抖动：每拍 0x0001/0 交替 60 拍，再保持 0 300 拍 -> 不应有任何按键事件 */
    vVrfInit("Scene H6: bounce 0x0001/0 every tick x60, then idle", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    fprintf(stdout, "-- H6: bounce --\n");
    for(ucIdx = 0; ucIdx < 30; ucIdx++){
        vVrfTick(0x0001, 1);
        vVrfTick(0, 1);
    }
    vVrfTick(0, 300);

    /* H7: Idle 之后再次按下，观察 Click/Idel/Click 的时序 */
    vVrfInit("Scene H7: click -> idle -> click again", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- H7: press10, release300, press10, release40 --\n");
    vVrfTick(0x0001, 10);
    vVrfTick(0, 300);
    vVrfTick(0x0001, 10);
    vVrfTick(0, 40);

    /* H8: usLongTime=0 钳制为 2, 多击键按住即 Long */
    vVrfInit("Scene H8: usLongTime=0 (clamp to 2), multi-click key", 3, 0, 15, 20, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- H8: press 12 ticks, release 30 ticks --\n");
    vVrfTick(0x0001, 12);
    vVrfTick(0, 30);

    /* H9: 多击键持续按住 66000 拍, 观察 usPressCnt(uint16) 回绕是否重复触发 Long */
    vVrfInit("Scene H9: hold 0x0001 for 66000 ticks (usPressCnt uint16 wrap)", 3, 75, 15, 20, 8, 0x0000, 0x0000);
    vVrfTick(0, 300);
    fprintf(stdout, "-- H9: hold 66000 ticks --\n");
    vVrfTick(0x0001, 66000);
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
    vVrfSceneParamClamp();
    vVrfSceneEdgeCases();
    return 0;
}

/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
