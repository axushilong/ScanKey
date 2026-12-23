/**
 * @file    xB.h
 * @author  axushilong@163.com
 * @version v0.0.3
 * @date    2026.12.22
 * @brief   xB 按键模块，所有按键默认支持单击、长按、Hold和多击,组合按键开启宏DE_OnlyClickForComb，则所有组合按键只支持单击。
 *          非组合按键的只支持单击的功能和不支持多击的功能可以配置。
 *
 * 版本记录:
 *   v0.0.2  2026.06.29  初始版本
 *   v0.0.3  2026.12.22  修复换键上报旧键时键值被新键覆盖的问题；
 *                       新增配置参数合法范围宏，vXB() 入口对越界配置自动钳制；
 *                       其余修改见 xB.c 文件头
 */
#ifndef __XB_H__
#define __XB_H__



#ifdef __cplusplus
extern "C"{
#endif

#include <stdint.h>



#define DE_NoPress (0)

/* 配置参数合法范围: vXB() 入口会按此范围对配置做钳制, 越界值取最近的边界值 */
#define DE_XBClickCntMin    (2)     /*!< ucClickCntMax 下限: 小于 2 时单击/多击计数无法正常结束 */
#define DE_XBClickCntMax    (8)     /*!< ucClickCntMax 上限: 受 ucMultiClickEvent 8 位长击位掩码限制 */
#define DE_XBDelayTimeMax   (253)   /*!< ucClickDelayTime 上限: 必须小于空闲判定拍数 254, 否则多击被 Idle 抢先清掉 */
#define DE_XBHoldTimeMin    (1)     /*!< ucHoldTime 下限: 0 会让 Hold 每拍触发一次 */
#define DE_XBLongTimeMin    (2)     /*!< usLongTime 下限: 小于 2 拍时 usPressCnt 从 1 起递增, Long 永远无法触发 */

// #define DE_OnlyClickForComb

typedef uint16_t uxWide_t;

// enum {
//     eXBEventIdel   = 0;
//     eXBEventClick  = 1,/*  */
//     eXBEventLong   = 2,
//     eXBEventHold   = 3,
//     eXBEventUp     = 4,
//     eXBEventClick2 = 5,
//     eXBEventClick3 = 6,
//     eXBEventClick4 = 7,
//     eXBEventClick5 = 8,
//     eXBEventClick6 = 9,
//     eXBEventClick7 = 10,
//     eXBEventClick8 = 11,
//     eXBEventError  = 0xff
// };

#define DE_XBEventIdel    (0)
#define DE_XBEventClick   (1)
#define DE_XBEventLong    (2)
#define DE_XBEventHold    (3)
#define DE_XBEventUp      (4)
// #define DE_XBEventClick2  (5)
// #define DE_XBEventClick3  (6)
// #define DE_XBEventClick4  (7)
// #define DE_XBEventClick5  (8)
// #define DE_XBEventClick6  (9)
// #define DE_XBEventClick7  (10)
// #define DE_XBEventClick8  (11)
#define DE_XBEventError   (0xff)

typedef uxWide_t (*puxFuncReadTypes)(void);
// typedef void (*pvFuncInitTypes)(void);
typedef void (*pvFuncEventHandlerTypes)(uxWide_t uxXBVal, uint8_t ucEvent, uint8_t ucClickCnt);
/* 回调参数约定:
 * ucClickCnt < 2 时: ucEvent = Click(1)/Long(2)/Hold(3)/Up(4)
 * ucClickCnt >= 2 时: ucEvent = ucMultiClickEvent 位掩码, bit(N-1)=第N击是长击
 *   例: 3击第1+3击长击 → ucClickCnt=3, ucEvent=0x05(bit0+bit2)
 */


typedef struct {
    uint8_t ucFilterTime;        // 消抖阈值   (默认3,  30ms@10ms)
    uint8_t usLongTime;          // 长按阈值   (默认75, 750ms, 合法范围 2~255)
    uint8_t ucHoldTime;          // Hold间隔   (默认15, 150ms, 合法范围 1~255)
    uint8_t ucClickDelayTime;    // 多击延迟   (默认20, 200ms, 合法范围 0~253)
    uint8_t ucClickCntMax;       // 最多支持多少连击 (合法范围 2~8)

    // const uint8_t *pucCap;       // 能力表 (可为NULL=全部支持多击)
    // uint8_t ucCapSize;           // 能力表大小
    uxWide_t uxCapOnlyClick;     // 配置按键只支持单击，只支持单击（长按、Hold和多击），肯定就不支持多击
    uxWide_t uxCapNoMultiClick;  // 配置按键不支持多击，支持单击、长按、Hold，不支持多击

    puxFuncReadTypes puxReadVal; // 读原始按键值回调 (必须)
    // pvFuncInitTypes  pvInit;     // GPIO初始化回调   (可为NULL)
    pvFuncEventHandlerTypes pvEventHandler; // 注册回调   (必须)
} stXBCfgTypes;

typedef struct {
    const stXBCfgTypes *pstXBCfg; // 配置 (只读引用)

    uint8_t ucFilterCnt;         // 消抖计数器
    uint8_t ucReleasCnt;         // 释放抬起后延迟计数器，多击、空闲判定
    uint16_t usPressCnt;         // 按下持续计数器
    uint8_t ucClickCnt;          // 连击次数 (1~8)
    uint8_t ucMultiClickEvent;   // 连击事件记录
    uxWide_t uxFilterValue;      // 消抖中稳定的按键值
    uxWide_t uxLastValue;        // 上次确认的按键值
    uxWide_t uxNotifyValue;      // 多击时，待上报的按键值; 空闲事件中也使用此值

    // fnKeyEvtHandler pfnHandler;  // 事件回调
} stXBTypes;

void vXB(stXBTypes * pstXB);

/*
使用示例：
1.创建静态按键实例并初始化
2.配置定时扫描xB程序
3.应用事件处理

static stXBCfgTypes stXBCfg = {
    .ucFilterTime = 3,
    .usLongTime = 75,
    .ucHoldTime = 15,
    .ucClickDelayTime = 20,
    .ucClickCntMax = 8,
    .uxCapNoMultiClick = 0x00000000,
    .uxCapOnlyClick = 0x00000000,
    .puxReadVal = puxReadVal,
    .pvEventHandler = pvEventHandler
};

stXBTypes stXB = {
    .pstXBCfg = &stXBCfg,
    .ucFilterCnt = 0,
    .ucReleasCnt = 0,
    .usPressCnt = 0,
    .ucClickCnt = 0,
    .ucMultiClickEvent = 0,
    .uxFilterValue = 0,
    .uxLastValue = 0,
    .uxNotifyValue = 0
};

// 周期扫描xB程序
vXB(&stXB);

*/

#ifdef __cplusplus
}
#endif

#endif

/*** (C) COPYRIGHT solonggroup.com ** axushilong@ 1 6 3 . com ***END OF FILE */

