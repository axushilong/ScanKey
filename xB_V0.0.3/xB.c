/**
 * @file    xB.c
 * @brief   通用按键扫描中间件 - 零硬件依赖实现
 * @author  axushilong@163.com
 * @version v0.0.3
 * @date    2026.12.22
 *
 * 核心设计:
 *   - puxReadVal读原始值 → 消抖 → 事件检测
 *   - 按键值 = 位掩码: 单键=单bit, 组合=多bit, 天然兼容
 *   - 所有硬件操作通过回调, 本文件不#include任何平台头文件
 *
 * 修改记录（相对 v0.0.2）:
 *   1. 修复换键时"先上报旧按键"分支中 uxNotifyValue 被提前改成新键值的问题:
 *      现在先回调旧键事件, 再把 uxNotifyValue 更新为新键值
 *   2. vXB() 入口对配置参数做合法性钳制: ucClickCntMax(2~8)、ucClickDelayTime(<=253)、
 *      ucHoldTime(>=1)、usLongTime(>=2), 越界取最近的边界值, 范围宏见 xB.h
 *   3. 保持松开分支调整判定顺序: 待上报点击的多击延迟判定优先于空闲(Idel)判定,
 *      且仅在没有待上报点击时才上报 Idel, 避免 Idel 清掉连击计数导致多击丢失
 *   4. 补充 #include <stdio.h>(printf 声明); 配置指针加 const; 局部事件变量改名 ucEvent 并改用 uint8_t
 *   5. usPressCnt 改为饱和计数(上限 0xFFFF): 多击键持续按住超过 65535 拍时 uint16 回绕,
 *      会再次命中 usPressCnt == usLongTime 导致 Long 被重复上报
 */

#include "xB.h"
#include <stdio.h>



/**
 * @brief  判断按键值是否按"只支持单击"处理(组合键看 DE_OnlyClickForComb 宏, 单键看 uxCapOnlyClick)
 * @param  uxXBCapOnlyClick: 只支持单击的按键位掩码
 * @param  uxXBValue: 待判断的按键值
 * @retval 非 0 表示按"只支持单击"处理, 0 表示不是
 */
static uint8_t ucIsOnlyClick(uxWide_t uxXBCapOnlyClick, uxWide_t uxXBValue){
    if(uxXBValue & (uxXBValue -1)){ //组合按键
    #if defined(DE_OnlyClickForComb)
        return 1;
    #else
        return 0;
    #endif
    }else{
        return (uxXBValue & uxXBCapOnlyClick);
    }
}

// static bool bIsNoMultiClick(uxWide_t uxXBCapNoMultiClick, uxWide_t uxXBValue){
//     // if(uxXBValue & (uxXBValue -1)){ //组合按键
//     //     return false;
//     // }else{
//     //     return uxXBValue & uxXBCapNoMultiClick;
//     // }
//     return (uxXBValue & (uxXBValue -1))? false : (uxXBValue & uxXBCapNoMultiClick);
// }
#define DE_IsNoMultiClick(a, b) ((b & (b -1)) ? 0 : (b & a))

/**
 * @brief  xB 按键周期扫描函数: 读原始键值、消抖、事件检测并通过回调上报
 * @param  pstXB: 指向按键实例(包含只读配置指针与运行状态)
 * @retval 无
 */
void vXB(stXBTypes * pstXB){
    const stXBCfgTypes * pstXBCfg = pstXB->pstXBCfg;
    uint8_t ucEvent = DE_XBEventIdel;                      /* 本次要上报的事件码或长击位掩码 */
    uint8_t ucClickDelayTime = pstXBCfg->ucClickDelayTime; /* 配置副本: 多击延迟 */
    uint8_t ucClickCntMax = pstXBCfg->ucClickCntMax;       /* 配置副本: 最大连击数 */
    uint8_t ucHoldTime = pstXBCfg->ucHoldTime;             /* 配置副本: Hold 间隔 */
    uint16_t usLongTime = pstXBCfg->usLongTime;            /* 配置副本: 长按阈值 */

    /* 配置参数合法性钳制: 越界值取最近的合法边界, 防止状态机异常(范围宏定义在 xB.h) */
    if(ucClickCntMax < DE_XBClickCntMin){
        ucClickCntMax = DE_XBClickCntMin;
    }else if(ucClickCntMax > DE_XBClickCntMax){
        ucClickCntMax = DE_XBClickCntMax;
    }
    if(ucClickDelayTime > DE_XBDelayTimeMax){
        ucClickDelayTime = DE_XBDelayTimeMax;
    }
    if(ucHoldTime < DE_XBHoldTimeMin){
        ucHoldTime = DE_XBHoldTimeMin;
    }
    if(usLongTime < DE_XBLongTimeMin){
        usLongTime = DE_XBLongTimeMin;
    }

    uxWide_t uxCurVal = pstXBCfg->puxReadVal(); /* 调用回调读取原始值 */
    /* 1.消抖 */
    if(uxCurVal != pstXB->uxFilterValue){
        pstXB->ucFilterCnt = 0;
        pstXB->uxFilterValue = uxCurVal;
        return;
    }
    if(pstXB->ucFilterCnt < pstXBCfg->ucFilterTime){
        pstXB->ucFilterCnt++;
        return;
    }
    /* 2.事件检测 */
    if(uxCurVal != pstXB->uxLastValue){ /* 值变化 */
        if/*松开开始*/(uxCurVal == DE_NoPress){ /* 变成无按键按下, 即松开 */
            //不是长按或按住后松开, 如果是只支持单击功能的按键松开, 则释放单击松开事件
            pstXB->ucReleasCnt = 1;
            if(ucIsOnlyClick(pstXBCfg->uxCapOnlyClick, pstXB->uxLastValue)){
                ucEvent = DE_XBEventUp; /* 单击松开事件 */
                printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                goto _LabelXBEventNotify;
            }
            if(DE_IsNoMultiClick(pstXBCfg->uxCapNoMultiClick, pstXB->uxLastValue)){ /* 不支持多击功能的按键松开 */
                if(pstXB->usPressCnt >= usLongTime){ /* 长按或按住后松开 */
                    ucEvent = DE_XBEventUp; /* 长按松开事件 */
                    printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                    goto _LabelXBEventNotify;
                }
                //不是长按或按住后松开，默认功能的按键松开，则释放松开单击事件
                pstXB->uxNotifyValue = pstXB->uxLastValue;
                ucEvent = DE_XBEventClick; /* 松开单击事件 */
                printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                goto _LabelXBEventNotify;
            }
            // 多击按键松开只在超过最大多击次数时才上报
            if(pstXB->ucClickCnt == ucClickCntMax){ //已经是最大多击次数时
                ucEvent = pstXB->ucMultiClickEvent;
                printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                goto _LabelXBEventNotify;
            }
        }else/*按下开始*/{ //变成其他键按下{1.从松开变到按下；2.从一个按键按下变到另一个按键按下}
            pstXB->usPressCnt = 1;
            if(uxCurVal != pstXB->uxNotifyValue){ // 从一个按键按下变到另一个按键按下
                /* 不同按键: 先上报旧按键(此时 uxNotifyValue 仍是旧键值), 再记录新按键值 */
                if(pstXB->ucClickCnt > 0 && pstXB->uxNotifyValue != DE_NoPress){
                    ucEvent = (pstXB->ucClickCnt >= 2) ? pstXB->ucMultiClickEvent : DE_XBEventClick;
                    printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                    pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                    pstXB->ucClickCnt = 0;
                    pstXB->ucMultiClickEvent = 0;
                }
                pstXB->uxNotifyValue = uxCurVal;    // 记录当前按键值
            }
            pstXB->ucClickCnt++;
            if(ucIsOnlyClick(pstXBCfg->uxCapOnlyClick, uxCurVal)){
                pstXB->uxNotifyValue = uxCurVal;
                ucEvent = DE_XBEventClick; /* 单击事件 */
                printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                goto _LabelXBEventNotify;
            }
            goto _LabelXBEnd;
        }
    }
    //保持松开uxCurVal == pstXB->uxLastValue == DE_NoPress
    if(uxCurVal == DE_NoPress){
        if(pstXB->ucReleasCnt < 254){ /* 松开计数递增, 上限 254 */
            pstXB->ucReleasCnt++;
        }
        /* 先处理待上报的点击: 松开达到多击延迟且未满最大连击数(多击判定优先于空闲判定) */
        if(pstXB->ucClickCnt > 0){
            if(pstXB->ucReleasCnt >= ucClickDelayTime && pstXB->ucClickCnt < ucClickCntMax){ //保持松开超过一定时间
                ucEvent = (pstXB->ucClickCnt >= 2) ? pstXB->ucMultiClickEvent : pstXB->ucMultiClickEvent ? DE_XBEventUp : DE_XBEventClick;
                printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                goto _LabelXBEventNotify;
            }
        }else if(pstXB->ucReleasCnt == 254){ /* 没有待上报点击且保持松开超过一定时间, 上报按键空闲事件 */
            pstXB->ucReleasCnt++;
            ucEvent = DE_XBEventIdel; /* 进入空闲状态 */
            printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
            goto _LabelXBEventNotify;
        }
        goto _LabelXBEnd;
    }
    //保持按下uxCurVal == pstXB->uxLastValue
    if(ucIsOnlyClick(pstXBCfg->uxCapOnlyClick, uxCurVal)){
        goto _LabelXBEnd;
    }
    if(pstXB->usPressCnt < 0xFFFFu){ /* 饱和计数, 防止 uint16 回绕后 Long 重复触发 */
        pstXB->usPressCnt++;
    }
    if(DE_IsNoMultiClick(pstXBCfg->uxCapNoMultiClick, pstXB->uxLastValue)){ /* 不支持多击功能的按键 */
        if(pstXB->usPressCnt == usLongTime){ /* 长按 */
            pstXB->uxNotifyValue = uxCurVal;
            ucEvent = DE_XBEventLong; /* 长按事件 */
            printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
            goto _LabelXBEventNotify;
        }
        if(pstXB->usPressCnt >= usLongTime + ucHoldTime){ /* 按住 */
            pstXB->usPressCnt = usLongTime;
            pstXB->uxNotifyValue = uxCurVal;
            ucEvent = DE_XBEventHold; /* 按住事件 */
            printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
            goto _LabelXBEventNotify;
        }
    }else{ /* 支持多击的按键, 长按只标记到 ucMultiClickEvent, 不立即上报 */
        if(pstXB->usPressCnt == usLongTime){ /* 长按标记 */
            pstXB->ucMultiClickEvent |= (1<<(pstXB->ucClickCnt-1)); /* bit(N-1)=第N击是长击 */
            if(pstXB->ucClickCnt == 1){
                ucEvent = DE_XBEventLong; /* 长按事件 */
                printf("xBEventNotify-%d: keyVal=%d, event=%d, clickCnt=%d\n", __LINE__, pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
                pstXB->uxLastValue = uxCurVal;
                return;
            }
        }
    }
    goto _LabelXBEnd;
_LabelXBEventNotify:
    pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, ucEvent, pstXB->ucClickCnt);
    pstXB->ucClickCnt = 0; /* 重置多击计数 */
    pstXB->ucMultiClickEvent = 0; /* 重置多击事件标记 */
_LabelXBEnd:
    pstXB->uxLastValue = uxCurVal;
}


/********************** (C) COPYRIGHT axushilong@163.com ***END OF FILE*****************/
