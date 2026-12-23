# 第二篇　原理详解与执行流程 {#doc2}

> 本篇讲“为什么这样写”：数据结构、一次 `vXB()` 调用的完整流程、消抖算法、四个分支的判定、事件时序、参数换算，以及源码中需要注意的已知问题。所有时序数值均来自 `xbGuide/verify/verifyTimeline.c` 在 PC 上的实测（10ms 一拍）。
> 配套阅读：[第一篇 快速上手](01-quickStart.md)、[第三篇 逐行代码解读](03-lineByLine.md)。
> 说明：为便于讲解，文中代码片段里夹在代码中间的中文行尾注释（如 `/* 计数清零 */`）是本文所加，原 `xB.c` 并非每行都有注释；行号均以原文件为准。

---

## 1. 设计思想

xB 全部逻辑都在一个函数 `vXB()` 里，没有状态机枚举、没有队列、没有动态内存。它的“状态”就是一组计数器和一个“最近键值”：

```
每 10ms：
  读一次原始键值（位掩码）
      │
      ▼
  消抖：新值要连续出现 ucFilterTime+2 次才被承认
      │
      ▼
  和上一拍认可的键值 uxLastValue 比较
      ├─ 不一样（键值变化）→ 松开开始 A / 按下开始 B
      └─ 一样  （状态保持）→ 保持松开 C / 保持按下 D
      │
      ▼
  需要上报时调用 pvEventHandler(键值, 事件码/长击位掩码, 连击次数)
```

三个核心设计：

1. **按键用位掩码表示**：`uxWide_t` 是 `uint16_t`，一个 bit 一个按键。所以“组合键”不需要特殊机制——`0x0001 | 0x0002 = 0x0003` 本身就是一个新键值。
2. **硬件与逻辑解耦**：`xB.c` 只通过 `puxReadVal()` 读硬件、通过 `pvEventHandler()` 交结果，自己不 include 任何平台头文件。换芯片只改读函数。
3. **事件用回调一次说清**：每个事件都带上“键值 + 事件码 + 连击次数”，业务层只需要一个 `if / switch` 就能分发。

![总体架构与数据流](svg/architecture.svg)

---

## 2. 数据结构

### 2.1 常量与类型（`xB.h` 第 22~60 行）

| 名称 | 定义 | 说明 |
| --- | --- | --- |
| `DE_NoPress` | `0` | 没有按键按下时的键值 |
| `uxWide_t` | `uint16_t` | 键值位宽，16 位对应最多 16 个键 |
| `puxFuncReadTypes` | `uxWide_t (*)(void)` | 读原始键值的回调类型 |
| `pvFuncEventHandlerTypes` | `void (*)(uxWide_t, uint8_t, uint8_t)` | 事件回调类型：`(键值, 事件码/长击位掩码, 连击次数)` |
| `DE_XBEventIdel` | `0` | 空闲 |
| `DE_XBEventClick` | `1` | 单击 |
| `DE_XBEventLong` | `2` | 长按到阈值 |
| `DE_XBEventHold` | `3` | 按住周期触发 |
| `DE_XBEventUp` | `4` | 松开 |
| `DE_XBEventError` | `0xff` | 保留，源码未使用 |
| `DE_OnlyClickForComb` | `xB.h` 第 24 行（被注释） | 定义后，所有多 bit 的组合键只支持单击 |

### 2.2 配置结构体 `stXBCfgTypes`（`xB.h` 第 68~83 行）

整个运行期间只读。字段作用见[第一篇 §4](01-quickStart.md)，这里补充源码层面的使用细节：

| 字段 | 在 `vXB()` 里怎么用 |
| --- | --- |
| `ucFilterTime` | 第 53 行 `if(ucFilterCnt < ucFilterTime){ ucFilterCnt++; return; }` 的阈值 |
| `usLongTime` | 第 68 行（松开时判断是否长按松开）、第 135/141 行（Long / Hold）、第 149 行（长击标记）比较 |
| `ucHoldTime` | 第 141 行 `usPressCnt >= usLongTime + ucHoldTime` 判断周期 Hold |
| `ucClickDelayTime` | 第 121 行 `ucReleasCnt >= ucClickDelayTime` 判断多击结束 |
| `ucClickCntMax` | 第 80 行（松开时是否已满连击数）、第 121 行（未满才走延迟）和第 150 行的 `1 << (ucClickCnt-1)` 前提 |
| `uxCapOnlyClick` | 传给 `ucIsOnlyClick()`：单键时判断该键是否“只支持单击” |
| `uxCapNoMultiClick` | 传给 `DE_IsNoMultiClick()`：单键时判断该键是否“不支持多击” |
| `puxReadVal` | 第 46 行每拍调用一次 |
| `pvEventHandler` | 所有事件上报的出口（第 93、155、163 行） |

### 2.3 运行状态 `stXBTypes`（`xB.h` 第 85~98 行）

| 字段 | 类型 | 作用 | 何时被写 |
| --- | --- | --- | --- |
| `pstXBCfg` | 配置指针 | 指向只读配置 | 初始化时由你赋值 |
| `ucFilterCnt` | `uint8_t` | 消抖计数：连续采到同一新值的次数 | 第 49 行清零、第 54 行递增，通过后保持不变 |
| `ucReleasCnt` | `uint8_t` | 松开后的拍数，用于多击延迟和 `Idel` 判定 | 第 61 行置 1；第 112 行递增；第 115 行过 254 后变 255 并停止 |
| `usPressCnt` | `uint16_t` | 按下持续的拍数，用于 Long / Hold | 第 86 行置 1；第 133 行递增；第 142 行重置为 `usLongTime` |
| `ucClickCnt` | `uint8_t` | 本次连击的击数 | 第 99 行递增；第 94/164 行清 0 |
| `ucMultiClickEvent` | `uint8_t` | 长击位掩码：bit(N-1) = 第 N 击是长击 | 第 150 行按位置 1；第 95/165 行清 0 |
| `uxFilterValue` | `uxWide_t` | 消抖中登记的“最近采样值” | 第 50 行在值变化时更新 |
| `uxLastValue` | `uxWide_t` | 上一拍确认的稳定键值 | 第 167 行每拍末尾更新（第 156 行提前更新并返回） |
| `uxNotifyValue` | `uxWide_t` | 当前统计中的键值，也是上报给回调的键值 | 第 74、91、97、101、136、143 行；通知时不清零 |

**初始化要求**：把 `stXBTypes` 全部清零，只赋 `pstXBCfg` 指向配置结构体即可（头文件示例也是这样写的）。

---

## 3. 一次 `vXB()` 调用的流程总览

![vXB 主流程图](svg/vxbFlow.svg)

`vXB()`（`xB.c` 第 40~168 行）从上到下的顺序：

1. **取配置指针**（第 41 行）。
2. **读原始键值**：`uxCurVal = pstXBCfg->puxReadVal();`（第 46 行）。
3. **消抖**（第 48~56 行）：不通过就直接 `return`，本拍什么都不做。
4. **判断键值是否变化**（第 58 行 `if(uxCurVal != pstXB->uxLastValue)`）：
   - 变化且新值为 0 → **A 松开开始**（第 59~84 行）；
   - 变化且新值非 0 → **B 按下开始**（第 85~107 行）；
   - 没变化 → 落到下面两段：
     - 当前值为 0 → **C 保持松开**（第 110~128 行）；
     - 当前值非 0 → **D 保持按下**（第 129~160 行）。
5. **上报**：任意分支跳转到 `_LabelXBEventNotify`（第 162~165 行）：调用 `pvEventHandler(uxNotifyValue, uiEvent, ucClickCnt)`，清 `ucClickCnt`、`ucMultiClickEvent`。
6. **收尾**：`_LabelXBEnd`（第 166~168 行）：`uxLastValue = uxCurVal`，函数结束。

四个分支的内部判定展开在[第 5 节](#sec-branches)；先看消抖。

---

## 4. 消抖：为什么是 `ucFilterTime + 2` {#sec-debounce}

核心代码只有 9 行（第 48~56 行）：

```c
if(uxCurVal != pstXB->uxFilterValue){   /* 采样值 ≠ 登记值 */
    pstXB->ucFilterCnt = 0;             /* 计数清零 */
    pstXB->uxFilterValue = uxCurVal;    /* 登记新的采样值 */
    return;
}
if(pstXB->ucFilterCnt < pstXBCfg->ucFilterTime){
    pstXB->ucFilterCnt++;               /* 计数 +1 */
    return;
}
/* 计数达到 ucFilterTime，才继续往下做事件检测 */
```

它**不是**“连续 N 次相同才承认”的写法，而是两个条件叠加：

- 第一次读到新值（`uxCurVal != uxFilterValue`）：立刻把 `uxFilterValue` 改成新值、计数清零，然后 `return`（这一拍不判事件）。
- 之后每一拍读到的值只要和 `uxFilterValue` 相同，计数就加 1；计数达到 `ucFilterTime` 的那一拍仍然 `return`（因为 `ucFilterCnt < ucFilterTime` 还成立）。
- 再下一拍，`ucFilterCnt < ucFilterTime` 不成立，才真正进入事件检测。

所以从“第一次读到新值”算起，一共需要 **`ucFilterTime + 2` 次连续相同的采样**：第 1 次（变化拍）+ `ucFilterTime` 次计数 + 1 次通过拍。默认 `ucFilterTime = 3` 时是 5 次，也就是变化拍之后再过 4 拍（40ms）才生效。

![消抖机制时序](svg/debounce.svg)

**中途抖动会怎样？** 假设读到新值 1 之后计数到 2，下一拍又读回旧值 0：`0 != uxFilterValue(1)` 成立，计数清零、`uxFilterValue` 改回 0，重新开始计数。因此抖动期间不会误触发，只是确认时间顺延。

**按键释放同样要走消抖**：松开也是“新值 0”，同样需要连续 `ucFilterTime + 2` 次采样为 0 才被承认。松开确认之后才会置 `ucReleasCnt = 1` 开始计时。

> 这里的 `ucFilterCnt` 在通过后停留在 `ucFilterTime`，不会清零；直到下一次采样值发生变化才会清零，所以“确认”之后的每一拍都直接进入事件检测。

---

## 5. 四个分支详解 {#sec-branches}

![四个分支的详细判定](svg/vxbBranches.svg)

先记住三个辅助判断（`xB.c` 第 18~38 行）：

```c
/* 判断“只支持单击”：多 bit（组合键）看宏；单 bit 看 uxCapOnlyClick 对应位 */
static uint8_t ucIsOnlyClick(uxWide_t uxXBCapOnlyClick, uxWide_t uxXBValue)
{
    if(uxXBValue & (uxXBValue - 1)){      /* 多 bit：组合键 */
#if defined(DE_OnlyClickForComb)
        return 1;
#else
        return 0;
#endif
    }else{                                /* 单 bit */
        return (uxXBValue & uxXBCapOnlyClick);
    }
}

/* 判断“不支持多击”：组合键一律不做此判断（返回 0）；单 bit 看 uxCapNoMultiClick */
#define DE_IsNoMultiClick(a, b) ((b & (b -1)) ? 0 : (b & a))
```

两者的返回值只作真/假使用（非 0 即为真）。

### 5.1 A　松开开始（`uxCurVal == 0` 且 `uxLastValue != 0`）

进入条件：**上一拍是某个非 0 键值，这一拍变成 0**（且消抖已通过）。代码第 59~84 行。

1. `ucReleasCnt = 1`（开始计松开时长）。
2. 用**上一拍的键值** `uxLastValue` 判断按键类型：
   - **只支持单击（含开宏的组合键）** → 上报 `Up`（第 62~66 行）。`uxNotifyValue` 是按下时记录的键值，`ucClickCnt` 已在按下时被清 0。
   - **不支持多击**：
     - 若 `usPressCnt >= usLongTime`（这次按住达到过长按）→ 上报 `Up`（第 68~72 行）；
     - 否则 → `uxNotifyValue = uxLastValue`，上报 `Click`（第 74~77 行）。**这就是 NoMultiClick 键的单击在“松手瞬间”上报的原因。**
   - **支持多击的键（含未开宏的组合键）**：
     - 若 `ucClickCnt == ucClickCntMax`（正好满连击数）→ 立即上报多击事件（`ucEvent = ucMultiClickEvent`，第 80~84 行），不等延迟；
     - 否则**不跳转**，继续往下落入 C（保持松开），由 C 判断多击延迟。

### 5.2 B　按下开始（`uxCurVal != 0` 且 `uxCurVal != uxLastValue`）

进入条件：**键值从 0 变为非 0，或从一个非 0 键值直接变成另一个非 0 键值**（滑键/组合键）。代码第 85~107 行。

1. `usPressCnt = 1`（开始计按压时长）。
2. 若 `uxCurVal != uxNotifyValue`（新按下的键不是正在统计的那个键）：
   - 若 `ucClickCnt > 0` 且 `uxNotifyValue != DE_NoPress`：说明上一个键的连击还没上报——**先上报旧键**（`ucClickCnt >= 2` 时报长击位掩码，否则报 `Click`），然后清 `ucClickCnt`、`ucMultiClickEvent`（第 89~96 行）。
   - `uxNotifyValue = uxCurVal`（第 97 行）。
   - ⚠ 第 91 行在回调**之前**就改了 `uxNotifyValue`，所以“上报旧键”的分支实际把新键值传给了回调（见[§10 问题 1](#sec-known-slide)）。
3. `ucClickCnt++`（第 99 行）：每按下一次加 1，这就是“连击次数”。
4. 若 `ucIsOnlyClick(uxCapOnlyClick, uxCurVal)` 为真（该键只支持单击）→ `uxNotifyValue = uxCurVal`，立即上报 `Click`（第 100~104 行）。
5. 否则跳到 `_LabelXBEnd`（第 106 行）：这一拍不产生任何事件，等按住或松开再说。

### 5.3 C　保持松开（本拍与上一拍都是 0）

进入条件：**键值没有变化且当前为 0**（包括从 A 分支“不 goto”落下来）。代码第 110~128 行。

1. `ucReleasCnt` 递增，但封顶 254：`if(ucReleasCnt < 254) ucReleasCnt++;`（第 111~113 行）。
2. 当 `ucReleasCnt == 254` → 再自增一次变成 255，上报 `Idel`（第 114~118 行）；**只上报一次**（之后 `== 254` 不再成立）。
3. 若 `ucClickCnt > 0`（有未上报的点击），且 `ucReleasCnt >= ucClickDelayTime` 且 `ucClickCnt < ucClickCntMax`（第 121 行）：
   - `ucClickCnt >= 2` → 上报长击位掩码 `ucMultiClickEvent`（多击）；
   - `ucClickCnt == 1` → 若长击位非 0（这一击是长击）报 `Up`，否则报 `Click`（第 122 行）。
4. 否则 `goto _LabelXBEnd`。

> 多击延迟的计时就是 `ucReleasCnt`：从松开确认那一拍的 1 开始，到 `ucClickDelayTime` 时报出。`ucReleasCnt` 只在 A 分支被重新置 1，所以在“连续快速点击”的过程中被反复重置。

### 5.4 D　保持按下（本拍与上一拍都是同一个非 0 键值）

进入条件：**键值没有变化且非 0**。代码第 129~160 行。

1. 若该键只支持单击 → 跳到 `_LabelXBEnd`（第 130~132 行），按住期间不做任何事（`usPressCnt` 也不增加）。
2. `usPressCnt++`（第 133 行）。
3. 若 `DE_IsNoMultiClick(uxCapNoMultiClick, uxLastValue)` 为真（不支持多击的键）：
   - `usPressCnt == usLongTime` → `uxNotifyValue = uxCurVal`，上报 `Long`（第 135~140 行）；
   - `usPressCnt >= usLongTime + ucHoldTime` → 把 `usPressCnt` 重置为 `usLongTime`，上报 `Hold`（第 141~147 行）。由于重置，之后每经过 `ucHoldTime` 拍就会再次满足条件，形成周期连发。
4. 否则（支持多击的键）：
   - `usPressCnt == usLongTime` 时：`ucMultiClickEvent |= 1 << (ucClickCnt-1)`（第 150 行，记录“第 N 击是长击”）；
   - 只有当 `ucClickCnt == 1`（这是第 1 击）时才立即上报 `Long`，并把 `uxLastValue` 设好直接 `return`（第 151~158 行）——注意这里**没有**走 `_LabelXBEventNotify`，所以 `ucClickCnt` 和 `ucMultiClickEvent` 保留到松手后一起处理；
   - `ucClickCnt >= 2` 时只置位、不上报；多击键也没有 Hold。

### 5.5 上报与收尾

```c
_LabelXBEventNotify:
    pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, uiEvent, pstXB->ucClickCnt);
    pstXB->ucClickCnt = 0;
    pstXB->ucMultiClickEvent = 0;
_LabelXBEnd:
    pstXB->uxLastValue = uxCurVal;
```

- 绝大多数事件走 `_LabelXBEventNotify`：回调一次、清连击计数与长击位掩码，再走 End。
- 唯一的例外是 D 分支第 155 行的“第 1 击长按 `Long`”：直接调回调后 `uxLastValue = uxCurVal; return;`，计数保留（这样松手后还能在 C 里报 `Up`）。
- 无事件的路径直接跳 End，只更新 `uxLastValue`。

---

## 6. 按键类型 × 事件矩阵 {#sec-matrix}

| 按键类型 | 如何配置 | 按下确认那一拍 | 按住期间 | 松手确认那一刻 | 松手之后（延迟 `ucClickDelayTime`） |
| --- | --- | --- | --- | --- | --- |
| **支持多击**（默认） | 两个掩码都不含该位 | 无事件（`ucClickCnt++`） | 第 1 击到 `usLongTime`：`Long`；第 2 击起长按只置长击位 | 若 `ucClickCnt == ucClickCntMax`：立即多击 | `ucClickCnt ≥ 2`：多击（位掩码）；`== 1` 且长击：`Up`；`== 1` 且短击：`Click` |
| **不支持多击** | `uxCapNoMultiClick` | 无事件 | 到 `usLongTime`：`Long`；之后每 `ucHoldTime`：`Hold` | `usPressCnt ≥ usLongTime` → `Up`；否则 → `Click` | 无 |
| **只支持单击** | `uxCapOnlyClick` | 立即 `Click` | 无事件 | 立即 `Up` | 无 |
| **组合键（开宏）** | 多 bit 值 + 定义 `DE_OnlyClickForComb` | 立即 `Click` | 无事件 | 立即 `Up` | 无 |
| **组合键（未开宏）** | 多 bit 值 | 同“支持多击” | 同“支持多击” | 同“支持多击” | 同“支持多击” |
| 任意类型 | — | — | — | — | 空闲约 2.54s：`Idel`（只报一次，直到下次按键再计时） |

补充：

- 同一键同时写进 `uxCapOnlyClick` 和 `uxCapNoMultiClick` 时，`ucIsOnlyClick` 先被判断，按“只支持单击”处理。
- 多击键的第 1 击长按：先立即 `Long`（`ucClickCnt = 1`），松手延迟后 `Up`（`ucClickCnt = 1`）；中间不会再有 Hold。
- 多击键“第 1 击短、第 2 击长”的松手结果：`ucClickCnt = 2`、`ucEvent = 0x02`；不会单独出现 `Long`。
- 组合键值 `0x0003` 若未开宏，在用户看来就是另一个“普通多击键”，与 `0x0001`、`0x0002` 没有区别。

---

## 7. 事件时序实测

以下数值由 `verify/verifyTimeline.c` 实测得到（10ms 一拍，`ucFilterTime=3、usLongTime=75、ucHoldTime=15、ucClickDelayTime=20、ucClickCntMax=8`），对应 `verify/shots/outDefault.txt` 与 `outComb.txt`。

### 7.1 支持多击的键

![多击键时序](svg/timingMultiClick.svg)

| 场景 | 波形 | 实测事件（拍号 / 参数） |
| --- | --- | --- |
| 短按 150ms 后松开 | 按下 15 拍、松开 40 拍 | 松开首拍 315 → `Click(0x0001, clickCnt=1)` 于第 337 拍（+22 拍） |
| 双击（间隔 5 拍） | 按 10 → 松 5 → 按 10 → 松 | 松手首拍 380 → `Multi(0x0001, ucEvent=0x00, clickCnt=2)` 于第 402 拍（+22 拍） |
| 三击，第 2 击长按 | 按 10 → 松 5 → 按 90 → 松 5 → 按 10 → 松 | 第 2 击按住期间只置 `bit1`；最终 `Multi(0x0001, ucEvent=0x02, clickCnt=3)` 于第 562 拍 |
| 单次长按 1 秒 | 按 100 拍、松 40 拍 | `Long(0x0001, clickCnt=1)` 于第 658 拍（按下首拍 580 + 78 拍）；`Up(0x0001, clickCnt=1)` 于第 702 拍（松手首拍 680 + 22 拍） |
| 连击 8 次 | 按 5 / 松 5，重复 8 次 | 第 8 击松手确认那一拍（第 799 拍）立即 `Multi(0x0001, ucEvent=0x00, clickCnt=8)` |

### 7.2 不支持多击的键

![不支持多击键时序](svg/timingNoMultiClick.svg)

参数改为 `usLongTime=60（600ms）、ucHoldTime=10（100ms）`，键 `0x0002` 在 `uxCapNoMultiClick` 中：

| 场景 | 实测事件 |
| --- | --- |
| 短按 200ms 后松开（按 20 拍、松 30 拍） | 松手首拍 320 → 第 324 拍（确认当拍）`Click(0x0002, clickCnt=1)` |
| 长按 1.3 秒后松开（按 130 拍） | 按下确认 354 → 第 428 拍 `Long(0x0002, clickCnt=1)`（确认 +74 拍）；第 443、458、473 拍 `Hold(0x0002, clickCnt=0)`（每 15 拍一次）；松手首拍 480 → 第 484 拍 `Up(0x0002, clickCnt=0)` |

### 7.3 只单击键、开宏组合键

![只单击键/组合键时序](svg/timingOnlyClick.svg)

| 场景 | 实测事件 |
| --- | --- |
| OnlyClick 键 `0x0004`：按 15 拍后松 | 第 304 拍 `Click(0x0004, clickCnt=1)`（按下首拍 300 + 4）；第 319 拍 `Up(0x0004, clickCnt=0)`（松手首拍 315 + 4） |
| 组合键 `0x0005`（开宏）：同时按 15 拍后松 | 第 304 拍 `Click(0x0005, clickCnt=1)`；第 319 拍 `Up(0x0005, clickCnt=0)` |
| 组合键 `0x0005`（开宏）：按住 100 拍 | 第 349 拍 `Click`；第 449 拍 `Up`（按住期间无 `Long`、无 `Hold`） |
| 组合键 `0x0005`（未开宏）：同时按 15 拍后松 | 第 337 拍 `Click(0x0005, clickCnt=1)`（与普通多击键一致，松手 +22 拍）；按住 100 拍时第 423 拍 `Long`、第 467 拍 `Up` |

### 7.4 上电空闲

- 上电后不按任何键：第 257 次调用 `vXB()`（拍号 256，约 2.56s）上报一次 `Idel(0x0000, clickCnt=0)`，之后不再重复。
- 每次按键松开后，`ucReleasCnt` 从 1 重新计数，到 254 时再报一次 `Idel`：从松开首拍算约 256 拍（2.56s）。

### 7.5 多击位掩码与实测对照

在 `verifyTimeline.c` 场景 A3 中，第 2 击长按 90 拍后，实测 `ucEvent = 0x02, ucClickCnt = 3`：
- `0x02 = 0b010`，`bit1 = 1` → 第 `1+1 = 2` 击是长击；
- `(0x02 >> (2-1)) & 0x01 = 1` → 确认为长击。

---

## 8. 参数与时间的换算公式 {#sec-time}

记号：`F = ucFilterTime`、`L = usLongTime`、`H = ucHoldTime`、`D = ucClickDelayTime`、`T = 10ms`（一拍）。下表均按 `T = 10ms`、`F = 3`、`L = 75`、`H = 15`、`D = 20` 给出实测参照。

| 项目 | 公式（拍） | 数值（拍 / ms） | 实测依据 |
| --- | --- | --- | --- |
| 电平变化 → 消抖确认 | 变化拍 + `F + 1` | 4 拍 / 40ms（共 `F+2 = 5` 次采样） | 按下首拍 580 → 确认拍 584 |
| 按下首拍 → `Long`（第一击 / NoMultiClick） | `F + L` | 78 拍 / 780ms | 580 → 658 |
| 按下确认拍 → `Long` | `L - 1` | 74 拍 / 740ms | 584 → 658 |
| `Long` → 第 1 次 `Hold` | `H` | 15 拍 / 150ms | 428 → 443 |
| `Hold` 周期间隔 | `H` | 15 拍 / 150ms | 443 → 458 → 473 |
| 松开首拍 → 无延迟类上报（`Up` / NoMultiClick 的 `Click` / `Up`） | `F + 1` | 4 拍 / 40ms | 315 → 319 |
| 松开首拍 → 多击延迟类上报（多击键的 `Click` / 多击 / `Up`） | `F + D - 1` | 22 拍 / 220ms | 315 → 337 |
| 松开首拍 → `Idel` | `F + 253` | 256 拍 / 2.56s | 上电 step 0 → Idel 在 step 256 |
| 满 `ucClickCntMax` 的那一击松开 → 多击 | `F + 1`（确认当拍，无延迟） | 4 拍 / 40ms | 松手首拍 795 → 799 |

> 用这些公式可以反推参数：例如想要“单击确认更快”，把 `ucClickDelayTime` 改小；想要“长按 1.5 秒”，把 `usLongTime` 设为 150（10ms 一拍）。注意改 `T`（调用周期）会同比缩放以上所有时间。

---

## 9. 消抖与多击之间的交互细节

几个容易看错的点，单独列出来：

1. **`ucFilterCnt` 不是“每拍都加”**：只有在采样值等于 `uxFilterValue` 时才加，否则清零。抖动越厉害，确认越晚。
2. **消抖未通过时整拍 return**：本拍既不算 `usPressCnt`，也不算 `ucReleasCnt`。所以所有计时都是从“确认拍”开始算的，公式里才有 `F + 1` 之类的项。
3. **多击中的间隔**：两击之间松开的时间必须小于 `ucClickDelayTime`（松开确认拍的 `ucReleasCnt` 到 20 之前必须再次按下并确认）。实测松手 5 拍后再次按下可正常连击；松手 40 拍则第一击已经按 `Click` 上报、第二击重新开始计数。
4. **`ucReleasCnt` 只在 A 分支置 1**：连续连击过程中每次松手都会重新置 1，所以多击延迟是从“最后一次松手”开始算的。
5. **多击键按压中途变长按**：长按被记录为位掩码的第 N 位；松手确认后才连同 `ucClickCnt` 一起上报。第 1 击例外（立即报 `Long`，松手报 `Up`）。
6. **`ucNotifyValue` 的作用**：它记录“当前这一串点击对应的键值”。同一个键连击时保持不变；滑到另一个键时会先上报旧键（见问题 1），再换成新键。
7. **按住只单击键**：D 分支第一步就 `goto end`，`usPressCnt` 不增长，所以不会有任何 Long/Hold。
8. **NoMultiClick 键的 `Click` 在上报前把 `uxNotifyValue` 设为 `uxLastValue`**（第 74 行）：因为这类键在按下时回调和计数都已清空，松手时需要用 `uxLastValue` 补回键值。

---

## 10. 已知问题与源码注意事项 {#sec-known}

> 以下结论都对照了 `xB.c` 的行号并经过实测验证。列出它们不是否定代码，而是让你在使用时知道边界在哪里、如何规避。
> 源码属于“只读参考”，本文不改动它；若要修复，请在你自己的工程副本中修改。

### 10.1 滑键/先后按时“上报旧键”分支的键值错误（`xB.c` 第 90~93 行） {#sec-known-slide}

**代码**：

```c
uiEvent = (pstXB->ucClickCnt >= 2) ? pstXB->ucMultiClickEvent : DE_XBEventClick;
pstXB->uxNotifyValue = uxCurVal;    /* 第 91 行：先改了键值 */
printf(...);
pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, uiEvent, pstXB->ucClickCnt); /* 第 93 行：传出去的是新键值 */
```

**现象（实测）**：
- 先按住 `0x0001` 20 拍，再变成 `0x0003`（没有松开），再松开：第 324 拍（`0x0003` 被确认的那一拍）回调收到 `Click(0x0003, clickCnt=1)`，第 362 拍又收到一次 `Click(0x0003, clickCnt=1)`。旧键 `0x0001` 的单击从未以 `0x0001` 上报。
- 开宏后：同一拍收到**两条**完全相同的 `Click(0x0003, clickCnt=1)`（一条来自本分支，一条来自第 100 行的“按下即报”）。

**影响**：只有“不松手直接变成另一个键值”的滑键操作受影响。单键单击/双击/长按都不经过这一分支，因为同一键的 `uxCurVal == uxNotifyValue`（第 87 行条件不成立）。

**规避**：组合键尽量同时按下；应用层对同一拍（同一时间戳）的重复事件去重；不设计滑键手势。

### 10.2 `ucClickCntMax` 必须取 2~8

- 长击位存在 `uint8_t ucMultiClickEvent`（8 位）。第 N 击占 `bit(N-1)`；N=9 时 `1 << 8 = 0x100` 被截断成 0，第 9 击长击无法记录。
- 实测取 **0**：第 1 击按下 `ucClickCnt` 变为 1，松开时第 80 行 `1 == 0` 不成立，C 分支第 121 行 `1 < 0` 也不成立 → 多击键的 Click / 多击全部丢失；更糟的是 `ucClickCnt` 不再被清零，逐次累加，导致 `ucClickCnt == 1` 的第 1 击长按 `Long` 也失效。
- 实测取 **1**：第 1 击松开确认时 `ucClickCnt == ucClickCntMax` 成立，立即上报 `ucMultiClickEvent = 0`，回调收到 `(键值, ucEvent=0, ucClickCnt=1)` 这种既不是 `Idel`（`clickCnt=0`）也不是 `Click` 的组合；长按后松手同样只收到 `ucEvent=0`。
- 结论：取 2~8；默认 8 表示支持到 8 连击。

### 10.3 `usLongTime` 的类型是 `uint8_t`

- 字段名叫 `usLongTime`（像 `unsigned short`），实际类型是 `uint8_t`，最大 255（10ms 一拍 = 2.55s）。需要更长要改 `xB.h` 第 70 行类型。第 141 行 `usLongTime + ucHoldTime` 会做整型提升，不会溢出。

### 10.4 `Idel` 的判定时间写死为 254 拍

- 第 111 行 `if(ucReleasCnt < 254)`、第 114 行 `if(ucReleasCnt == 254)` 是硬编码；原注释里的 `ucClickDelayTime + ucHoldTime` 并没有生效。空闲判定固定约 2.54s，与配置无关。
- 如果 `ucClickDelayTime` 配到大于 253，多击上报会晚于 `Idel`，`Idel` 先到（此时 `ucClickCnt` 还没清 0）。配置时保持 `ucClickDelayTime` 远小于 254 即可。

### 10.5 `xB.c` 使用了 `printf` 但没有 `#include <stdio.h>`

- 会出现编译警告（C99 起默认禁止隐式声明，部分编译器会报错）。第 64、70、76、82、92、103、117、123、138、145、153 行共 11 处 `printf`。
- 建议：在 `xB.c` 顶部补 `#include <stdio.h>`；量产工程可以把这 11 行注释掉（示例输出中的 `xBEventNotify-117:...` 就是它们打印的，`__LINE__` 是行号）。

### 10.6 第 41 行丢弃 `const` 限定

```c
stXBCfgTypes * pstXBCfg = pstXB->pstXBCfg;  /* pstXBCfg 是 const stXBCfgTypes * */
```

只是把它当只读使用，无运行时副作用；严格编译会有 `-Wdiscarded-qualifiers` 警告。可改为 `const stXBCfgTypes * pstXBCfg = pstXB->pstXBCfg;`（后续只是读取，不需要改）。

### 10.7 `Idel` 事件的键值是上一次的 `uxNotifyValue`

- 上报 `Idel` 时 `uxNotifyValue` 没有被清零，所以回调的 `uxVal` 可能是上次按键的键值（上电第一次空闲时为 0）。若业务按 `uxVal` 区分按键，请先判断 `ucEvent`。

### 10.8 `OnlyClick` 的判定会覆盖组合键的宏

`ucIsOnlyClick` 对多 bit 值直接返回 `DE_OnlyClickForComb` 是否定义，不再看 `uxCapOnlyClick`；对单 bit 值才看 `uxCapOnlyClick`。也就是说 `uxCapOnlyClick` 里写组合键值没有意义。

### 10.9 其他

- `DE_XBEventError`（0xff）在源码中没有被使用。
- 第 44 行 `uint32_t uiEvent` 与回调的 `uint8_t ucEvent` 存在隐式截断（实际取值 0~255，无影响）。
- 回调在 `vXB()` 中同步执行：不要在回调里做耗时操作或阻塞等待，否则节拍被拉长，所有时间判定都会偏慢；建议只置标志，由主循环处理。
- 同一个 `stXBTypes` 实例不要在中断和主循环里同时调用（`vXB()` 不可重入）。
- 不要用 `uint8_t` 存 `0x0000` 这种 16 位键值（`uxWide_t` 为 `uint16_t`）。

---

## 11. 小结

- 一个函数、三个计数器（`ucFilterCnt` / `usPressCnt` / `ucReleasCnt`）加两组计数（`ucClickCnt` / `ucMultiClickEvent`），完成了消抖、单击、多击、长按、Hold、组合键的全部识别。
- 理解的关键是四件事：**消抖多两拍**（`F+2` 次采样）、**计时从确认拍开始**、**各类型键的分支入口不同**（`ucIsOnlyClick` / `DE_IsNoMultiClick` / 默认多击）、**上报统一清计数**。
- 记住边界：`ucClickCntMax` 2~8、`usLongTime` 8 位、`Idel` 254 拍、滑键有键值错误、缺 `stdio.h`。

---

**下一篇**：[第三篇　逐行代码解读](03-lineByLine.md) — 按行号逐句解释 `xB.h` 与 `xB.c`。
