# 第三篇　逐行代码解读 {#doc3}

> 本篇按行号逐段解释 `xB_V0.0.2/xB.h`（143 行）与 `xB_V0.0.2/xB.c`（170 行）的每一处代码。行号与仓库中的原文件一一对应。表格里的“代码”列是对原文的摘录或概括（行号为准）；给出完整代码块的地方按原样摘录（压缩空白、不改语义），为讲解所加的说明会单独标注。
> 想先知道“怎么用”看[第一篇](01-quickStart.md)；想先知道“整体原理”看[第二篇](02-principle.md)。

---

## 1. 阅读约定

- 源码原样保留，不做任何修改；所有“建议”只针对你自己工程里的副本。
- 每段用三列表格：**行号 / 代码 / 作用与注意**。连续几行属于同一件事时合并说明。
- `⚠` 表示这里有需要留意的边界或已知问题（汇总见[第二篇 §10](02-principle.md)）。

---

## 2. `xB.h` 逐段解读

### 2.1 文件头与保护（第 1~20 行）

| 行号 | 代码 | 作用与注意 |
| --- | --- | --- |
| 1~8 | `/** @file xB.h ... @brief ... */` | Doxygen 风格文件头：文件名、作者、版本 v0.0.2、日期 2026.06.29、摘要。摘要里写“所有按键默认支持单击、长按、Hold 和多击”，是概括说法——**实际只有“不支持多击”的键才有 Hold**，以[事件矩阵](02-principle.md#sec-matrix)为准 |
| 9~10 | `#ifndef __XB_H__` / `#define __XB_H__` | 头文件保护，防止重复包含 |
| 14~16 | `#ifdef __cplusplus extern "C"{ #endif` | 供 C++ 工程包含时保持 C 链接 |
| 18 | `#include <stdint.h>` | 用 `uint8_t`、`uint16_t`、`uint32_t`；这是整个头文件唯一的 include |
| 22 | `#define DE_NoPress (0)` | “无按键”的键值。所有“没有键按下”的判断都和它比较 |

### 2.2 开关与类型（第 24~26 行）

| 行号 | 代码 | 作用与注意 |
| --- | --- | --- |
| 24 | `// #define DE_OnlyClickForComb` | **被注释的编译开关**。取消注释（或在编译 `xB.c` 时用 `-DDE_OnlyClickForComb`）后，所有组合键（多 bit 值）按“只支持单击”处理：按下即 `Click`、松开即 `Up`。⚠ 宏必须在编译 `xB.c` 时生效 |
| 26 | `typedef uint16_t uxWide_t;` | 键值类型：16 位，最多 16 个按键 |

### 2.3 事件常量（第 28~56 行）

第 28~42 行是一段被注释掉的 `enum`（早期版本用枚举，现在改成宏，枚举里还有分号笔误，已弃用，勿启用）。第 44~56 行是现行事件宏：

| 行号 | 宏 | 值 | 含义 |
| --- | --- | --- | --- |
| 44 | `DE_XBEventIdel` | 0 | 空闲（Idel 为源码原拼写） |
| 45 | `DE_XBEventClick` | 1 | 单击 |
| 46 | `DE_XBEventLong` | 2 | 长按到阈值 |
| 47 | `DE_XBEventHold` | 3 | 按住周期触发（连发） |
| 48 | `DE_XBEventUp` | 4 | 松开 |
| 49~55 | （注释掉的 `Click2`~`Click8`） | — | 旧方案用不同事件码区分连击次数，现已改用 `ucClickCnt` 参数，不再使用 |
| 56 | `DE_XBEventError` | 0xff | 保留值，源码中未使用 |

> 事件码与“长击位掩码”共用回调的 `ucEvent` 参数：`ucClickCnt < 2` 时是事件码，`ucClickCnt >= 2` 时是位掩码（见第 60 行说明）。

### 2.4 回调类型（第 58~65 行）

| 行号 | 代码 | 作用与注意 |
| --- | --- | --- |
| 58 | `typedef uxWide_t (*puxFuncReadTypes)(void);` | 读原始键值的函数指针类型：无参，返回 16 位位掩码 |
| 59 | `// typedef void (*pvFuncInitTypes)(void);` | 旧的“初始化回调”已注释；现在由用户自己初始化 GPIO，不在模块内做 |
| 60 | `typedef void (*pvFuncEventHandlerTypes)(uxWide_t uxXBVal, uint8_t ucEvent, uint8_t ucClickCnt);` | 事件回调类型，三个参数：键值、事件码/长击位掩码、连击次数 |
| 61~65 | 注释：`ucClickCnt < 2 时: ucEvent = Click(1)/Long(2)/Hold(3)/Up(4)`；`ucClickCnt >= 2 时: ucEvent = ucMultiClickEvent 位掩码, bit(N-1)=第N击是长击`；`例: 3击第1+3击长击 → ucClickCnt=3, ucEvent=0x05(bit0+bit2)` | 这是回调参数最重要的约定，**回调里必须先看 `ucClickCnt`** |

### 2.5 配置结构体 `stXBCfgTypes`（第 68~83 行）

| 行号 | 代码 | 作用与注意 |
| --- | --- | --- |
| 69 | `uint8_t ucFilterTime; // 消抖阈值 (默认3, 30ms@10ms)` | 消抖阈值。注释里的“30ms”是阈值本身；实际确认时间是“连续 `ucFilterTime+2` 次采样”，按 10ms 计算约 40ms 后生效 |
| 70 | `uint8_t usLongTime; // 长按阈值 (默认75, 750ms)` | ⚠ 类型是 `uint8_t`（不是 `unsigned short`），最大 255 |
| 71 | `uint8_t ucHoldTime; // Hold间隔 (默认15, 150ms)` | Hold 周期，仅在“不支持多击”的键上生效 |
| 72 | `uint8_t ucClickDelayTime; // 多击延迟 (默认20, 200ms)` | 松手后等多久判定“点击结束” |
| 73 | `uint8_t ucClickCntMax; // 最多支持多少连击` | ⚠ 必须 2~8；受 `ucMultiClickEvent` 8 位限制 |
| 75~76 | `// const uint8_t *pucCap;` `// uint8_t ucCapSize;` | 旧方案的“能力表”已注释掉，现在用下面的两个位掩码 |
| 77 | `uxWide_t uxCapOnlyClick;` | “只支持单击”的按键位掩码（多个键可共用一个掩码，按位或） |
| 78 | `uxWide_t uxCapNoMultiClick;` | “不支持多击”的按键位掩码 |
| 80 | `puxFuncReadTypes puxReadVal;` | 读原始键值回调，**必须**非空，否则第 46 行会调用空指针 |
| 81 | `// pvFuncInitTypes pvInit;` | 已弃用 |
| 82 | `pvFuncEventHandlerTypes pvEventHandler;` | 事件回调，**必须**非空，否则第 163 行会调用空指针 |

### 2.6 运行状态结构体 `stXBTypes`（第 85~98 行）

| 行号 | 字段 | 作用 |
| --- | --- | --- |
| 86 | `const stXBCfgTypes *pstXBCfg;` | 指向只读配置。初始化时必须赋值，之后不要改 |
| 88 | `uint8_t ucFilterCnt;` | 消抖计数 |
| 89 | `uint8_t ucReleasCnt;` | 松开计数：多击延迟、`Idel` 都用它 |
| 90 | `uint16_t usPressCnt;` | 按下计数：`Long`、`Hold` 用它 |
| 91 | `uint8_t ucClickCnt;` | 连击次数 |
| 92 | `uint8_t ucMultiClickEvent;` | 长击位掩码（bit(N-1) = 第 N 击长击） |
| 93 | `uxWide_t uxFilterValue;` | 消抖期间登记的采样值 |
| 94 | `uxWide_t uxLastValue;` | 上一拍确认的稳定键值 |
| 95 | `uxWide_t uxNotifyValue;` | 当前统计中的键值，也是上报给回调的键值 |
| 97 | `// fnKeyEvtHandler pfnHandler;` | 旧字段，已注释 |

字段的详细读写时机见[本篇 §4](#sec-varread)。

### 2.7 函数声明与使用示例（第 100~143 行）

| 行号 | 内容 | 说明 |
| --- | --- | --- |
| 100 | `void vXB(stXBTypes * pstXB);` | 唯一的对外函数。每 10ms 调一次 |
| 102~135 | 使用示例注释 | 三步：① 创建 `stXBCfg` 并逐项赋值、创建 `stXB` 并绑定 `pstXBCfg`；② 周期扫描 `vXB(&stXB)`；③ 在 `pvEventHandler` 里处理事件。⚠ 示例里用了 `.field = value` 的指定初始化，老编译器（C89）不支持时改成逐项赋值 |
| 137~139 | `#ifdef __cplusplus } #endif` | 与第 14 行配对 |
| 141 | `#endif` | 与第 9 行配对 |
| 143 | 版权注释 | `solonggroup.com` |

---

## 3. `xB.c` 逐段解读

### 3.1 文件头与包含（第 1~14 行）

| 行号 | 代码 | 作用 |
| --- | --- | --- |
| 1~12 | 文件头注释 | 写明核心设计：读原始值→消抖→事件检测；按键值用位掩码；硬件操作全部走回调。注意第 9 行注释写的是 `pfnReadRaw`，实际字段名是 `puxReadVal`（历史命名残留） |
| 14 | `#include "xB.h"` | 唯一的包含。⚠ 没有 `#include <stdio.h>`，后面 11 处 `printf` 属于隐式声明 |

### 3.2 辅助判断（第 18~38 行）

**`ucIsOnlyClick()`（第 18~28 行）**：判断某个键值是否按“只支持单击”处理。

```c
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
```

| 行号 | 说明 |
| --- | --- |
| 19 | `uxXBValue & (uxXBValue - 1)`：值里有没有 2 个及以上 bit。非 0 → 组合键；为 0 → 单 bit（或 0） |
| 20~24 | 组合键路径：定义了 `DE_OnlyClickForComb` 返回 1，否则返回 0。**组合键的“只单击”只看宏，不看 `uxCapOnlyClick`** |
| 25~27 | 单键路径：返回 `uxXBValue & uxXBCapOnlyClick`（非 0 即该键在掩码中）。返回值当布尔用 |

第 30~37 行是被注释掉的旧函数 `bIsNoMultiClick`（用 `bool`，已移除），等价于第 38 行的宏。

**`DE_IsNoMultiClick(a, b)`（第 38 行）**：

```c
#define DE_IsNoMultiClick(a, b) ((b & (b -1)) ? 0 : (b & a))
```

- `a` 是 `uxCapNoMultiClick` 掩码，`b` 是键值。
- `b` 是多 bit（组合键）→ 返回 0：**组合键永远不算“不支持多击”**。
- `b` 是单 bit → 返回 `b & a`：该键是否在“不支持多击”掩码里。

> 这两个判断都没有防“值为 0”的特殊处理：`0 & (0-1)` 为 0，会走单 bit 分支并返回 0，结果仍是假，不会误判。

### 3.3 `vXB()` 入口与消抖（第 40~56 行）

```c
40  void vXB(stXBTypes * pstXB){
41      stXBCfgTypes * pstXBCfg = pstXB->pstXBCfg;
43      // static uxWide_t uxNotifyVal = DE_NoPress; // 事件通知值
44      uint32_t uiEvent;
46      uxWide_t uxCurVal = pstXBCfg->puxReadVal(); // 调用回调读取原始值
```

| 行号 | 说明 |
| --- | --- |
| 41 | 取出配置指针。⚠ 左侧是非 const 指针而右侧是 `const`，编译器会给警告（只读使用，无实际影响） |
| 43 | 注释掉的旧变量 |
| 44 | `uiEvent` 保存本次要上报的事件码或长击位掩码，**未初始化**；每条 `goto _LabelXBEventNotify` 之前都先赋值，不会读未初始化值 |
| 46 | 每拍读一次原始键值，记为 `uxCurVal` |

```c
47      /* 1.消抖 */
48      if(uxCurVal != pstXB->uxFilterValue){
49          pstXB->ucFilterCnt = 0;
50          pstXB->uxFilterValue = uxCurVal;
51          return;
52      }
53      if(pstXB->ucFilterCnt < pstXBCfg->ucFilterTime){
54          pstXB->ucFilterCnt++;
55          return;
56      }
```

| 行号 | 说明 |
| --- | --- |
| 48 | 本拍采样和“登记值”不同 → 值刚变化 |
| 49~51 | 计数清零、登记新值、**直接返回**（这一拍不判事件） |
| 53 | 采样与登记值相同，但计数还没到阈值 |
| 54~55 | 计数 +1，直接返回 |
| 56 之后 | 计数已达到 `ucFilterTime` → 消抖通过，进入事件检测。综合起来需要 `ucFilterTime + 2` 次连续相同采样（详见[第二篇 §4](#sec-debounce)） |

### 3.4 键值变化分支（第 57~108 行）

```c
57      /* 2.事件检测 */
58      if(uxCurVal != pstXB->uxLastValue){ // 值变化
59          if/*松开开始*/(uxCurVal == DE_NoPress){ // 变成无按键按下，即松开
```

第 58 行是“本次是变化，还是保持不变”的总闸门。进入后第 59 行再分“松开”与“按下”。

#### 3.4.1 松开开始（第 59~84 行）

```c
61              pstXB->ucReleasCnt = 1;
62              if(ucIsOnlyClick(pstXBCfg->uxCapOnlyClick, pstXB->uxLastValue)){
63                  uiEvent = DE_XBEventUp; // 单击松开事件
64                  printf(...);
65                  goto _LabelXBEventNotify;
66              }
```

| 行号 | 说明 |
| --- | --- |
| 61 | 开始计松开时间。后续的 C 分支会把 `ucReleasCnt` 从 1 往上加 |
| 62 | **用 `uxLastValue`（刚松开的键）判断是否 OnlyClick** |
| 63~65 | 是 → 组装 `Up`，先执行第 64 行的调试打印，再跳到第 162 行的 `_LabelXBEventNotify` 上报 |

```c
67              if(DE_IsNoMultiClick(pstXBCfg->uxCapNoMultiClick, pstXB->uxLastValue)){ //不支持多击功能的按键松开
68                  if(pstXB->usPressCnt >= pstXBCfg->usLongTime){ // 长按或按住后松开
69                      uiEvent = DE_XBEventUp; // 长按松开事件
70                      printf(...);
71                      goto _LabelXBEventNotify;
72                  }
73                  //不是长按或按住后松开，默认功能的按键松开，则释放松开单击事件
74                  pstXB->uxNotifyValue = pstXB->uxLastValue;
75                  uiEvent = DE_XBEventClick; // 松开单击事件
76                  printf(...);
77                  goto _LabelXBEventNotify;
78              }
```

| 行号 | 说明 |
| --- | --- |
| 67 | 用 `uxLastValue` 判断是否“不支持多击”。组合键不会进入这里（`DE_IsNoMultiClick` 对多 bit 返回 0） |
| 68~72 | 这次按住达到过长按（`usPressCnt >= usLongTime`，注意是 `>=`）→ 报 `Up`（长按松开） |
| 74~77 | 否则是短按松手 → 先把 `uxNotifyValue` 补成 `uxLastValue`（因为这类键按下时没设置过），再报 `Click` |

```c
79              // 多击按键松开只在超过最大多击次数时才上报
80              if(pstXB->ucClickCnt == pstXBCfg->ucClickCntMax){ //已经是最大多击次数时
81                  uiEvent = pstXB->ucMultiClickEvent;
82                  printf(...);
83                  goto _LabelXBEventNotify;
84              }
85          }else/*按下开始*/{
```

| 行号 | 说明 |
| --- | --- |
| 80 | 剩下来的就是“支持多击的键”。如果这一串点击的次数已经等于上限（第 8 击） |
| 81~83 | 立即上报多击：`uiEvent = ucMultiClickEvent`（长击位掩码），此时 `ucClickCnt` 保持等于上限 |
| 84 之后 | 不 `goto`：继续向下落入 C 分支（保持松开），本拍由 C 继续判断多击延迟 |

#### 3.4.2 按下开始（第 85~107 行）

```c
85          }else{ // 变成其他键按下{1.从松开变到按下；2.从一个按键按下变到另一个按键按下}
86              pstXB->usPressCnt = 1;
87              if(uxCurVal != pstXB->uxNotifyValue){ // 从一个按键按下变到另一个按键按下
88                  /* 不同按键: 先上报旧按键 */
89                  if(pstXB->ucClickCnt > 0 && pstXB->uxNotifyValue != DE_NoPress){
90                      uiEvent = (pstXB->ucClickCnt >= 2) ? pstXB->ucMultiClickEvent : DE_XBEventClick;
91                      pstXB->uxNotifyValue = uxCurVal;    // 记录当前按键值
92                      printf(...);
93                      pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, uiEvent, pstXB->ucClickCnt);
94                      pstXB->ucClickCnt = 0;
95                      pstXB->ucMultiClickEvent = 0;
96                  }
97                  pstXB->uxNotifyValue = uxCurVal;    // 记录当前按键值
98              }
99              pstXB->ucClickCnt++;
```

| 行号 | 说明 |
| --- | --- |
| 86 | 每次新的按下都从 1 开始计按压时长 |
| 87 | 新按下的键是否与“当前统计的键”不同：首次按下（`uxNotifyValue` 为 0）与滑到别的键时为真；同一键连击时为假（`uxNotifyValue` 仍是该键） |
| 89 | 上一串点击还没上报（`ucClickCnt > 0`）且 `uxNotifyValue` 有效 |
| 90 | 旧键要上报的事件：连击 ≥ 2 报长击位掩码，否则报 `Click` |
| 91 | ⚠ **先把 `uxNotifyValue` 改成了新键 `uxCurVal`** |
| 93 | 回调拿到的键值是第 91 行改过的新值 —— 所以“先上报旧键”的本意被破坏了（见[第二篇 §10.1](#sec-known-slide)） |
| 94~95 | 旧键上报后清空连击计数与长击位 |
| 97 | 记录新键，作为接下来统计的对象 |
| 99 | 连击次数 +1。这一行在“按下”时无条件执行 |

```c
100             if(ucIsOnlyClick(pstXBCfg->uxCapOnlyClick, uxCurVal)){
101                 pstXB->uxNotifyValue = uxCurVal;
102                 uiEvent = DE_XBEventClick; // 单击事件
103                 printf(...);
104                 goto _LabelXBEventNotify;
105             }
106             goto _LabelXBEnd;
107         }
```

| 行号 | 说明 |
| --- | --- |
| 100 | 新按下的键只支持单击（或开了组合键宏且是多 bit 值） |
| 101~104 | 立即上报 `Click`（`ucClickCnt` 此时为 1，由上报节点清 0） |
| 106 | 普通键按下这一拍不产生事件，直接去 End 更新 `uxLastValue` |

### 3.5 保持松开分支 C（第 109~128 行）

```c
109     //保持松开uxCurVal == pstXB->uxLastValue == DE_NoPress
110     if(uxCurVal == DE_NoPress){
111         if(pstXB->ucReleasCnt < 254){// pstXBCfg->ucClickDelayTime + pstXBCfg->ucHoldTime){
112             pstXB->ucReleasCnt++;
113         }
114         if(pstXB->ucReleasCnt == 254){// pstXBCfg->ucClickDelayTime + pstXBCfg->ucHoldTime){ //保持松开超过一定时间，上报按键空闲事件
115             pstXB->ucReleasCnt++;
116             uiEvent = DE_XBEventIdel; // 进入空闲状态
117             printf(...);
118             goto _LabelXBEventNotify;
119         }
120         if(pstXB->ucClickCnt > 0){//有多击事件要处理
121             if(pstXB->ucReleasCnt >= pstXBCfg->ucClickDelayTime  && pstXB->ucClickCnt < pstXBCfg->ucClickCntMax){ //保持松开超过一定时间
122                 uiEvent = (pstXB->ucClickCnt >= 2) ? pstXB->ucMultiClickEvent : pstXB->ucMultiClickEvent ? DE_XBEventUp : DE_XBEventClick;
123                 printf(...);
124                 goto _LabelXBEventNotify;
125             }
126         }
127         goto _LabelXBEnd;
128     }
```

| 行号 | 说明 |
| --- | --- |
| 110 | 本拍与上一拍都是 0：“保持松开”。从 A 分支“不 goto”落下来时也会进到这里 |
| 111~113 | `ucReleasCnt` 递增到 254 为止（注释是旧写法，现在的 254 是硬编码） |
| 114~119 | 达到 254 → 再自增到 255（作为“已上报过”的标记），上报 `Idel`。因为上限 254，之后不会重复上报 |
| 120 | 还有未上报的连击 |
| 121 | 两个条件同时成立才上报：① 松开时间达到 `ucClickDelayTime`；② 连击数未满 `ucClickCntMax`（满的情形已在 A 分支第 80 行即时处理） |
| 122 | 事件选择：`ucClickCnt >= 2` → 长击位掩码（多击）；`ucClickCnt == 1` → 若长击位非 0（这一击是长击）报 `Up`，否则报 `Click`。三元表达式嵌套为“先判多击，再判是否长击” |
| 127 | 其余情况无事件 |

### 3.6 保持按下分支 D（第 129~160 行）

```c
129     //保持按下uxCurVal == pstXB->uxLastValue
130     if(ucIsOnlyClick(pstXBCfg->uxCapOnlyClick, uxCurVal)){
131         goto _LabelXBEnd;
132     }
133     pstXB->usPressCnt++;
134     if(DE_IsNoMultiClick(pstXBCfg->uxCapNoMultiClick, pstXB->uxLastValue)){ //不支持多击功能的按键松开
135         if(pstXB->usPressCnt == pstXBCfg->usLongTime){ // 长按
136             pstXB->uxNotifyValue = uxCurVal;
137             uiEvent = DE_XBEventLong; // 长按事件
138             printf(...);
139             goto _LabelXBEventNotify;
140         }
141         if(pstXB->usPressCnt >= pstXBCfg->usLongTime + pstXBCfg->ucHoldTime){ // 按住
142             pstXB->usPressCnt = pstXBCfg->usLongTime;
143             pstXB->uxNotifyValue = uxCurVal;
144             uiEvent = DE_XBEventHold; // 按住事件
145             printf(...);
146             goto _LabelXBEventNotify;
147         }
148     }else{ // 支持多击的按键，长按只标记到 ucMultiClickEvent，不立即上报
```

| 行号 | 说明 |
| --- | --- |
| 130~132 | 只支持单击的键：按住期间什么都不做，`usPressCnt` 也不加 |
| 133 | 其余键每拍把按住时长 +1（按下那一拍在第 86 行已置 1） |
| 134 | 用 `uxLastValue` 区分“不支持多击”与“支持多击”（此时它与当前键值相同） |
| 135~140 | 不支持多击的键：时长到达 `usLongTime` 的那一拍上报 `Long` |
| 141~147 | 继续按住到 `usLongTime + ucHoldTime` → 把 `usPressCnt` **重置为 `usLongTime`**，上报 `Hold`。重置让下一轮又要经过 `ucHoldTime` 拍才再次满足 141 行，从而形成周期连发 |
| 148 起 | 支持多击的键：只到 `usLongTime` 时做“长击标记” |

```c
149         if(pstXB->usPressCnt == pstXBCfg->usLongTime){ // 长按标记
150             pstXB->ucMultiClickEvent |= (1<<(pstXB->ucClickCnt-1)); // bit(N-1)=第N击是长击
151             if(pstXB->ucClickCnt == 1){
152                 uiEvent = DE_XBEventLong; // 长按事件
153                 printf(...);
154                 // goto _LabelXBEventNotify;
155                 pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, uiEvent, pstXB->ucClickCnt);
156                 pstXB->uxLastValue = uxCurVal;
157                 return;
158             }
159         }
160     }
161     goto _LabelXBEnd;
```

| 行号 | 说明 |
| --- | --- |
| 149 | 只在恰好到达 `usLongTime` 的那一拍进入一次 |
| 150 | `ucClickCnt` 从 1 开始：第 N 击对应的位是 `1 << (N-1)`。⚠ N 最大 8（受 `uint8_t` 限制） |
| 151~158 | 只有第 1 击才立即报 `Long`；第 2 击及以后只记录位，等松手后随多击事件一起上报 |
| 155 | 直接调回调（不走上报节点），所以 `ucClickCnt`、`ucMultiClickEvent` 不会被清 |
| 156~157 | 先把 `uxLastValue` 更新为当前值再返回——因为没走 End 节点 |
| 161 | 其他情况走 End |

### 3.7 上报节点与收尾（第 162~168 行）

```c
162 _LabelXBEventNotify:
163     pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, uiEvent, pstXB->ucClickCnt);
164     pstXB->ucClickCnt = 0; // 重置多击计数
165     pstXB->ucMultiClickEvent = 0; // 重置多击事件标记
166 _LabelXBEnd:
167     pstXB->uxLastValue = uxCurVal;
168 }
```

| 行号 | 说明 |
| --- | --- |
| 162~163 | 统一上报：`uxNotifyValue` 为键值，`uiEvent` 为事件码/位掩码，`ucClickCnt` 为连击次数 |
| 164~165 | 每次上报后清空连击计数与长击位掩码（`Idel` 也走这里，此时两者本就为 0） |
| 166~167 | 所有分支最终都会到这里（除了第 157 行的提前 return），把本拍的键值记为“上一拍键值” |
| 168 | 函数结束，等待下一次 10ms 调用 |

---

## 4. 状态变量“谁改谁读”速查 {#sec-varread}

| 字段 | 被哪些行写 | 被哪些行读 | 会不会被自动清零 |
| --- | --- | --- | --- |
| `ucFilterCnt` | 49 清 0；54 自增 | 53 | 不自动，只有采样值变化时清 |
| `uxFilterValue` | 50 | 48 | 否 |
| `ucReleasCnt` | 61 置 1；112 自增；115 变 255 | 111、114、121 | 每次松开重新置 1 |
| `usPressCnt` | 86 置 1；133 自增；142 重置 | 68、135、141、149 | 每次按下重新置 1 |
| `ucClickCnt` | 99 自增；94、164 清 0 | 80、89、90、121、122、150、151、155、163 | 每次上报清 0 |
| `ucMultiClickEvent` | 150 置位；95、165 清 0 | 81、90、122 | 每次上报清 0 |
| `uxNotifyValue` | 74、91、97、101、136、143 | 87、89、93、163、155 | 否（`Idel` 时保留上一次的值） |
| `uxLastValue` | 156、167 | 58、62、67、74、134 | 每拍末尾更新 |
| `uiEvent`（局部） | 每条上报前 | 163、155 | 局部变量 |

---

## 5. 读源码最容易看错的 8 处

1. **`ucFilterTime` 不是“采样次数”**：实际需要连续 `ucFilterTime + 2` 次采样才确认（第 48~56 行）。
2. **`usPressCnt == usLongTime` 与 `usPressCnt >= usLongTime` 并存**：第 135 行是 `==`（Long 只发一次），第 68 行是 `>=`（松开判断是否长按松开）。第 141 行是 `>=`（周期 Hold）。
3. **`ucClickCnt++` 在第 99 行，先于只单击判断**：所以 OnlyClick 键的 `Click` 回调也能看到 `ucClickCnt = 1`。
4. **第 80 行的 `== ucClickCntMax` 与第 121 行的 `< ucClickCntMax` 成对**：满连击时在松开那一拍就报，不满才走 C 分支延迟。
5. **第 122 行的三元表达式**：`>=2` 一律报位掩码（包括值为 0 的情况，0 表示全短击）；`==1` 时再按“长击位是否为 0”区分 `Up` 与 `Click`。
6. **第 141 行重置 `usPressCnt`** 不是“归零”，而是 `= usLongTime`，所以 Hold 周期是 `ucHoldTime` 而不是 `usLongTime + ucHoldTime`。
7. **第 155~157 行没有走 `_LabelXBEventNotify`**：所以第 1 击长按的 `ucClickCnt` 不会被清，松手后还会用得上。
8. **第 46 行每拍只读一次硬件**：`puxReadVal()` 只在第 46 行被调用，不在别处读。

---

## 6. 行号 → 功能索引

| 行号（xB.c） | 功能 |
| --- | --- |
| 18~28 | `ucIsOnlyClick()`：只支持单击判断（含组合键宏） |
| 38 | `DE_IsNoMultiClick(a,b)` 宏：不支持多击判断（组合键返回 0） |
| 46 | 读原始键值 |
| 48~52 | 消抖：变化检测、登记新值、清零计数 |
| 53~56 | 消抖：计数累加 / 通过 |
| 58 | 值变化总闸门 |
| 59~84 | A 松开开始 |
| 61 | 松开计数置 1 |
| 62~66 | 只单击键松开 → Up |
| 67~78 | 不支持多击键松开 → Up（长按后）/ Click（短按） |
| 80~84 | 满连击 → 立即多击 |
| 85~107 | B 按下开始 |
| 86 | 按下计数置 1 |
| 87~98 | 换键处理（先报旧键 —— 有已知问题） |
| 99 | 连击计数 +1 |
| 100~105 | 只单击键按下 → Click |
| 110~128 | C 保持松开 |
| 111~113 | 松开计数递增（上限 254） |
| 114~119 | 到达 254 → Idel |
| 120~126 | 多击延迟到期 → Click / 多击 / Up |
| 130~132 | 只单击键按住 → 不处理 |
| 133 | 按住计数递增 |
| 134~147 | 不支持多击键：Long / 周期 Hold |
| 148~159 | 支持多击键：置长击位 / 第 1 击立即 Long |
| 162~165 | 上报节点 |
| 166~168 | 收尾：更新 `uxLastValue` |

---

**下一篇**：[第四篇　应用场景参考例程](04-examples.md) — 单击/多击、Hold 连发、组合键、综合面板四个可直接运行的例程。
