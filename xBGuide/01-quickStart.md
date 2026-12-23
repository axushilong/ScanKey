# 第一篇　快速上手与移植指南 {#doc1}

> **适用代码**：`xB_V0.0.2` 目录下的 `xB.h`、`xB.c`（版本 v0.0.2，2026.06.29）
> **本篇定位**：先讲“怎么用”。读完这一篇，你应当能回答：它做什么、怎么接进工程、参数怎么填、回调里会收到什么。
> 原理和执行流程见 [第二篇　原理详解与执行流程](02-principle.md)；逐行代码解释见 [第三篇](03-lineByLine.md)；例程见 [第四篇](04-examples.md)；从零操作见 [第五篇](05-stepByStep.md)。

---

## 1. 它是什么

xB 是一个 **按键扫描中间件**：每 10ms 调用一次 `vXB()`，它读一次按键原始值，经过消抖、计时、判定后，把识别出的结果通过回调函数告诉你的业务代码。

一句话概括它的五个特点：

| 特点 | 说明 |
| --- | --- |
| 零硬件依赖 | `xB.c` 只 `#include "xB.h"`，不包含任何芯片头文件；所有硬件访问都通过你提供的 `puxReadVal` 回调完成 |
| 位掩码表示按键 | 一个 bit 对应一个按键；组合键天然就是多个 bit 同时为 1（最多 16 个键） |
| 每个键可单独配能力 | 支持多击的键 / 不支持多击的键 / 只支持单击的键，用两个掩码分别配置 |
| 事件驱动 | 回调会告诉你：哪个键、什么事件、几次连击 |
| 无动态内存 | 配置和运行状态都是普通结构体，可以放在静态区 |

硬件怎么接都行（独立 GPIO、矩阵键盘、按键扩展芯片），只要 `puxReadVal()` 能返回“当前哪些键被按下”的 16 位掩码。例如 4 个独立按键就返回 `0x0001`、`0x0002`、`0x0004`、`0x0008` 的组合，两个键同时按下就是 `0x0003`。

---

## 2. 文件清单

| 路径 | 作用 |
| --- | --- |
| `xB_V0.0.2/xB.h` | 对外接口：类型、事件宏、配置结构体 `stXBCfgTypes`、运行结构体 `stXBTypes`、函数声明 `void vXB(stXBTypes *)` |
| `xB_V0.0.2/xB.c` | 核心实现：消抖、事件检测、四种分支处理、事件上报（全部在 `vXB()` 内） |
| `xbGuide/svg/` | 本篇及后续文档用到的原理图（SVG） |
| `xbGuide/examples/` | 可直接编译运行的参考例程（PC 模拟端口、STM32 移植端口） |
| `xbGuide/verify/` | 文档数据的实测验证台（把 `xB.c` 的行为按 10ms 拍打印出来） |

核心源码非常小：`.h` 143 行、`.c` 170 行，移植时只需要把这两个文件加入工程。

---

## 3. 三步移植总览

![xB 分层架构与数据流](svg/architecture.svg)

整个模块只有三处与你有关：

1. **读键值**：实现 `puxReadVal()`，把硬件按键状态拼成 16 位掩码返回；没有按键时返回 `0`。
2. **收事件**：实现 `pvEventHandler()`，根据 `(按键值, 事件码, 连击次数)` 执行你的业务。
3. **周期扫描**：每 **10ms** 调用一次 `vXB(&stXB)`（定时器中断、系统节拍钩子或主循环软定时均可，只要周期稳定）。

### 第 1 步：把两个文件加入工程

把 `xB.h` 和 `xB.c` 复制到工程（例如 `Core/Key/`），在包含路径中加入该目录，把 `xB.c` 加入编译列表。

### 第 2 步：定义配置、实例和两个回调

```c
#include "xB.h"

/* 读原始键值：PA0~PA3 低电平表示按下，拼成 bit0~bit3 */
uxWide_t uxXbReadRaw(void)
{
    uxWide_t uxVal = 0;

    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET) uxVal |= 0x0001;
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_RESET) uxVal |= 0x0002;
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2) == GPIO_PIN_RESET) uxVal |= 0x0004;
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_3) == GPIO_PIN_RESET) uxVal |= 0x0008;
    return uxVal;
}

/* 事件回调：哪个键、什么事件、几次连击 */
void vXbOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    if(ucClickCnt >= 2){
        /* 多击：ucEvent 是长击位掩码，不是事件码！ */
        if(uxVal == 0x0001 && ucClickCnt == 2 && ucEvent == 0x00){
            /* KEY1 双击 */
        }
        return;
    }
    if(ucEvent == DE_XBEventClick){        /* 单击 */ }
    else if(ucEvent == DE_XBEventLong){    /* 长按到阈值 */ }
    else if(ucEvent == DE_XBEventHold){    /* 按住后周期连发 */ }
    else if(ucEvent == DE_XBEventUp){      /* 松开（OnlyClick 键 / 长按后松开） */ }
    else if(ucEvent == DE_XBEventIdel){    /* 长时间空闲 */ }
}

/* 配置（必须逐项赋值，源码没有内置默认值） */
stXBCfgTypes stXbCfg = {
    .ucFilterTime     = 3,      /* 消抖阈值，3 拍 = 30ms 阈值 */
    .usLongTime       = 75,     /* 长按阈值，75 拍 = 750ms */
    .ucHoldTime       = 15,     /* Hold 间隔，15 拍 = 150ms */
    .ucClickDelayTime = 20,     /* 多击间隔，20 拍 = 200ms */
    .ucClickCntMax    = 8,      /* 最多 8 连击 */
    .uxCapOnlyClick   = 0x0000, /* 没有“只支持单击”的键 */
    .uxCapNoMultiClick= 0x0000, /* 所有键都支持多击 */
    .puxReadVal       = uxXbReadRaw,
    .pvEventHandler   = vXbOnEvent
};

stXBTypes stXb;                     /* 运行状态，清零即可 */

void vXbInit(void)
{
    stXb.pstXBCfg = &stXbCfg;       /* 绑定配置；其余字段为 0 */
}

void vXbScan10ms(void)              /* 每 10ms 调用一次 */
{
    vXB(&stXb);
}
```

> **注意**：`xB.c` 里用了 `printf` 打印调试信息，但没有 `#include <stdio.h>`，严格编译时会报警告。移植时建议在 `xB.c` 顶部补一行 `#include <stdio.h>`，或者把 11 处 `printf` 全部注释掉（见 [第五篇 §6](05-stepByStep.md)）。

### 第 3 步：每 10ms 调用一次 `vXB`

`vXB()` 的节拍就是所有时间的“尺子”：所有以“拍”为单位的参数乘以这个周期，才得到真实时间。例如 10ms 一拍时，`usLongTime = 75` 表示 750ms；如果改成 5ms 一拍，同样的 75 就变成 375ms，所有参数都要重算。**推荐固定 10ms 一拍**，本文所有时间换算均按 10ms 计。

---

## 4. 配置参数怎么填（`stXBCfgTypes`）

`stXBCfgTypes` 在 `xB.h` 第 68~83 行定义。**源码不会给任何默认值**（头文件注释里的“默认 3 / 75 / 15 / 20”只是推荐值，头文件末尾的示例也是手动逐项赋值）。每个字段的含义如下：

| 字段 | 类型 | 推荐值 | 含义 | 10ms 一拍时的实际效果 |
| --- | --- | --- | --- | --- |
| `ucFilterTime` | `uint8_t` | 3 | 消抖阈值（拍） | 新电平要**连续 `ucFilterTime + 2` 次**采样到才确认；3 时 = 5 次采样，按下首拍到确认约 40ms |
| `usLongTime` | `uint8_t` | 75 | 长按阈值（拍） | 按住到 `usLongTime`（`usPressCnt` 到 75）时上报 Long；从按下首拍算约 780ms（含 40ms 消抖确认） |
| `ucHoldTime` | `uint8_t` | 15 | Hold 间隔（拍） | Long 之后每 150ms 上报一次 Hold（仅“不支持多击”的键） |
| `ucClickDelayTime` | `uint8_t` | 20 | 多击延迟（拍） | 松开确认后约 220ms 没有新按下，就判定这一串点击结束并上报（用于单击/多击键） |
| `ucClickCntMax` | `uint8_t` | 8 | 最多连击次数 | 必须取 **2~8**（取 0 时多击键的 Click 不再上报，取 1 时松开上报 `ucEvent=0` 的异常事件，均经实测）；达到这个次数时松开确认那一拍立即上报多击 |
| `uxCapOnlyClick` | `uxWide_t` | 0x0000 | 这些 bit 对应的键**只支持单击** | 按下即上报 Click，松开即上报 Up；无长按、无 Hold、无多击 |
| `uxCapNoMultiClick` | `uxWide_t` | 0x0000 | 这些 bit 对应的键**不支持多击** | 支持单击（松手报 Click）、长按（Long）、Hold 连发（松手报 Up）；不产生多击 |
| `puxReadVal` | 函数指针 | 必填 | 读原始键值 | 每拍调用一次，返回 16 位按键位掩码，无按键返回 0 |
| `pvEventHandler` | 函数指针 | 必填 | 事件回调 | 每次事件调用一次，参数见第 6 节 |

两条容易忽略的限制：

- **`usLongTime` 的类型是 `uint8_t`**（最大 255）：10ms 一拍时长按最长 2.55s；要更长必须修改字段类型，不能只改数值。
- **`ucClickCntMax` 必须取 2~8**：长击位掩码存在 `uint8_t` 的 `ucMultiClickEvent` 里，第 N 击占 bit(N-1)，第 9 击需要 bit8，放不下；实测取 0 时多击键的 Click/多击全部丢失且计数累加，取 1 时松手会上报 `ucEvent=0`、`ucClickCnt=1` 的异常事件。

---

## 5. 按键能力怎么配（两个掩码）

两个能力掩码都是 **16 位位掩码**，某个 bit 为 1 表示“该 bit 对应的按键具有这种属性”：

| 掩码 | 含义 | 该键的行为 |
| --- | --- | --- |
| `uxCapOnlyClick` | 只支持单击 | 按下确认→立即 Click；松开确认→立即 Up。**没有** Long、Hold、多击、延迟 |
| `uxCapNoMultiClick` | 不支持多击 | 短按松手→Click；按住→Long，之后每 `ucHoldTime` 一次 Hold；长按松手→Up。**没有**多击 |
| （都不在）| 默认：支持多击 | 短按→延时后 Click；长按→Long（仅单次按压时立即报）+ 松手延时后 Up；连击→延时后上报多击（`ucEvent` 为长击位掩码）；**没有** Hold |
| 组合键（多 bit 值） | 默认不开宏 | 与“默认多击键”行为相同 |
| 组合键（多 bit 值） | 编译时定义了 `DE_OnlyClickForComb` | 与“只支持单击”行为相同：按下即 Click，松开即 Up |

![按键值 = 位掩码](svg/keyValueMask.svg)

补充说明：

1. **同一个键同时写进两个掩码时，`uxCapOnlyClick` 优先生效**（代码先判断 OnlyClick）。
2. **`DE_OnlyClickForComb` 是编译期开关**：在 `xB.h` 第 24 行被注释掉了。要启用，在**编译 `xB.c` 时**定义它（例如 gcc 加 `-DDE_OnlyClickForComb`，Keil 在 C/C++ 预定义宏里加），或者取消 `xB.h` 第 24 行的注释。只在自己应用文件里 `#define` 无效，因为判断发生在 `xB.c` 的 `ucIsOnlyClick()` 里。
3. **组合键是“多 bit 同时为 1”的值**：例如 `0x0001 | 0x0002 = 0x0003`。判断一个键值是单键还是组合键的方法：`uxVal & (uxVal - 1)`，非 0 即组合键。

---

## 6. 回调会收到什么

### 6.1 回调签名

```c
typedef void (*pvFuncEventHandlerTypes)(uxWide_t uxXBVal, uint8_t ucEvent, uint8_t ucClickCnt);
```

| 参数 | 含义 |
| --- | --- |
| `uxXBVal` | 按键值（位掩码）。多击时是那个键值；空闲 `Idel` 时是上一次的键值或 0 |
| `ucEvent` | 当 `ucClickCnt` 小于 2 时是**事件码**；当 `ucClickCnt` 大于等于 2 时是**长击位掩码** |
| `ucClickCnt` | 连击次数：1 表示单次按压；2 及以上表示连击次数 |

### 6.2 事件码

| 宏 | 值 | 含义 | 什么时候上报 | 此时 `ucClickCnt` 实测值 |
| --- | --- | --- | --- | --- |
| `DE_XBEventIdel` | 0 | 空闲（Idle） | 长时间没有按键（见 §7） | 0 |
| `DE_XBEventClick` | 1 | 单击 | OnlyClick 键：按下确认；NoMultiClick 键：松手确认；多击键：松手后延迟确认 | 1 |
| `DE_XBEventLong` | 2 | 长按到阈值 | NoMultiClick 键：按住到 `usLongTime`；多击键：**仅第 1 击**按住到 `usLongTime` | 1 |
| `DE_XBEventHold` | 3 | 按住周期触发 | 仅 NoMultiClick 键：Long 之后每 `ucHoldTime` 一次 | 0 |
| `DE_XBEventUp` | 4 | 松开 | OnlyClick 键：松开确认；NoMultiClick 键：长按后松开确认；多击键：长按后松开并延迟确认 | 1 或 0（见下） |
| `DE_XBEventError` | 0xff | 保留 | 源码中未使用 | — |

> 原宏名 `DE_XBEventIdel` 为源码原样拼写（不是 Idle），引用时请保持原样，否则编译不过。
> 各事件在不同按键类型下的 `ucClickCnt`：多击键长按松开 `Up` 时是 1；OnlyClick 键与 NoMultiClick 键的 `Up` 是 0；Hold 是 0。写回调时若不需要区分，可忽略 `ucClickCnt`。

### 6.3 多击：`ucClickCnt` 与 `ucEvent` 的组合

当 `ucClickCnt >= 2` 时，`ucEvent` 不是事件码，而是 **长击位掩码**：`bit(N-1) = 1` 表示第 N 击是长击。例如“三击，第 1、3 击是长击” → `ucClickCnt = 3`，`ucEvent = 0x05`。

![回调参数编码规则](svg/multiClickMask.svg)

判断第 N 击是否长击：`(ucEvent >> (N-1)) & 0x01`。

回调里推荐先判断 `ucClickCnt` 再判断 `ucEvent`：

```c
if(ucClickCnt >= 2){
    /* 多击：ucEvent 是位掩码，0x00 也可能是“多击且全部短击” */
}else{
    /* 单次按压：ucEvent 是 DE_XBEventClick / Long / Hold / Up / Idel */
}
```

---

## 7. 时间轴一览（10ms 一拍、推荐参数）

下表是 PC 验证台实测的数值（`verify/verifyTimeline.c`，详细输出见[第二篇 §8](02-principle.md#sec-time)），可以当作“标准答案”来判断你的移植是否正确：

| 动作 | 实测结果（10ms 一拍，`ucFilterTime=3`） |
| --- | --- |
| 电平发生变化 → 生效 | 变化拍之后第 4 拍（共 5 次连续采样，约 40ms 后确认） |
| 多击键：松手 → 单击 Click | 松手首拍后 22 拍（约 220ms） |
| 多击键：按下首拍 → Long | 78 拍（约 780ms，其中 40ms 为消抖确认） |
| 多击键：长按后松手 → Up | 松手首拍后 22 拍（约 220ms） |
| NoMultiClick 键：松手 → Click / Up | 松手确认当拍（松手首拍后 4 拍） |
| NoMultiClick 键：Long → 第 1 次 Hold | 间隔 15 拍（150ms）；之后每 15 拍一次 |
| OnlyClick 键：按下 → Click、松开 → Up | 各自确认当拍（按下首拍后 4 拍 / 松手首拍后 4 拍） |
| 组合键（开宏）：按下 → Click、松开 → Up | 各自确认当拍（同上） |
| 到达 `ucClickCntMax` 的那一击松手 | 松手确认当拍立即上报多击（不等待 `ucClickDelayTime`） |
| 上电后第一次 `Idel` | 第 257 次调用时（约 2.57s） |
| 按键松开后 → `Idel` | 从松开确认拍算 252 拍（约 2.52s；从松开首拍算约 2.56s） |

---

## 8. 移植检查清单

- [ ] `xB.c` 已加入工程编译；`xB.h` 所在目录已加入包含路径。
- [ ] `puxReadVal` 返回的是 **位掩码**（按下为 1），没有按下时返回 `0`；与 `uxCapOnlyClick`、`uxCapNoMultiClick` 中的位定义一致。
- [ ] `pvEventHandler` 非空，不会在回调里阻塞很久（回调在 `vXB()` 内同步执行）。
- [ ] `vXB()` 的调用周期稳定为 10ms（所有参数按此换算）。
- [ ] 整机只在一个地方调用 `vXB()`；同一组按键只对应一个 `stXBTypes` 实例。
- [ ] 上电后先给 `stXB.pstXBCfg` 赋值（其余字段可为 0）；不要在 `vXB()` 运行中修改配置。
- [ ] 硬件上没接的键，掩码里保持 0，不要配置对应的 bit。
- [ ] `stXBCfgTypes` 的每个字段都显式赋值（不要依赖“默认值”）。
- [ ] 若启用组合键只单击，确认 `DE_OnlyClickForComb` 对 `xB.c` 生效。
- [ ] 建议处理 `printf` 缺失 `stdio.h` 的警告（补头文件或注释掉打印）。

---

## 9. 常见问题

**Q1：为什么按下去半天没反应？**
先看你的按键配置：多击键（默认）的 Click 要等松手后约 220ms 才上报；NoMultiClick 键的 Click 在松手确认时上报；OnlyClick 键才是按下即上报。若确实没事件，检查 `vXB()` 是否在周期调用、`puxReadVal` 是否真的返回了非 0。

**Q2：为什么长按会先收到 `Long`，松手又收到 `Up`？**
多击键长按（第 1 击）在按住到 `usLongTime`（`usPressCnt` 到 75）时立即上报 `Long`，松手延迟后上报 `Up`；NoMultiClick 键同理（Long → 可能若干 Hold → Up）。`Up` 可用于“长按结束/保存”等收尾动作。

**Q3：为什么一直收不到 `Hold`？**
Hold 只对 **NoMultiClick 键**产生。默认的“支持多击”的键长按只产生一次 `Long`，没有 Hold。要实现“按住连续加音量”，请把该键的 bit 写进 `uxCapNoMultiClick`。

**Q4：组合键为什么按一次上报了两次，或者还上报了单键？**
同时按下（同一时刻两个 bit 为 1）只会上报组合键值；先后按下会先记录先按的键，并在加上第二个键的那一拍多上报一次（详见[第二篇 §10 已知问题](02-principle.md#sec-known)）。建议组合键两个按键同步按下，或在应用层对同一时刻的重复事件去重。

**Q5：编译为什么报 `printf` 隐式声明警告/错误？**
`xB.c` 使用了 `printf` 但没有 `#include <stdio.h>`。解决：在 `xB.c` 顶部加上 `#include <stdio.h>`，或把 11 处 `printf` 注释掉。

**Q6：`DE_XBEventIdel` 为什么拼成 Idel？**
这是源码的原始拼写。为保持兼容，请直接使用这个宏，不要自己另起名字。

**Q7：为什么上电 2 秒多以后才收到第一条事件？**
那是一条 `Idel`（空闲）事件：上电后没有按键，`ucReleasCnt` 从 0 数到 254 后上报一次（实测第 257 次调用）。它之后不会再重复，直到下一次按键松开后重新计时。

---

## 10. 已知限制（摘要）

以下问题在[第二篇 §10](02-principle.md#sec-known)有完整的行号级说明；这里先给出结论，便于你在设计阶段避开：

| 现象 | 建议 |
| --- | --- |
| 从一个键“滑”到另一个键时，旧键的事件会带上新键值（实测会出现两次同键值 Click） | 避免依赖滑键操作；应用层去重 |
| `ucClickCntMax` 必须 2~8：超过 8 位掩码放不下，取 0/1 时 Click 丢失或上报异常事件 | 配置时限制在 2~8 |
| `usLongTime` 类型是 `uint8_t`，最长 2.55s | 需要更长的长按要改类型 |
| `Idel` 的等待时间是写死的 254 拍（约 2.54s），与参数无关 | 需要别的空闲时长需改源码 |
| 多击键没有 Hold；OnlyClick 键没有 Long/Hold/多击 | 按需求选按键类型 |
| `xB.c` 缺 `stdio.h`；`vXB()` 内有一处丢弃 `const` 的赋值 | 移植时补头文件，编译告警可忽略 |
| `Idel` 事件不携带“当前键值”，而是上次 `uxNotifyValue` | 回调里不要把 `Idel` 的键值当有效按键 |

---

**下一篇**：[第二篇　原理详解与执行流程](02-principle.md) — 从“读值 → 消抖 → 四分支 → 上报”完整拆解每一处判定。
