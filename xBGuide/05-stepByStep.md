# 第五篇　新手指南：从零把项目跑起来 {#doc5}

> 本篇是**一步一步的实操教程**：不需要你事先懂 STM32，只要能在 Windows 上敲命令，就能在半小时内看到按键识别的完整效果，并知道每一步自己在做什么。所有命令与输出都在本机实测过；你的输出可能因换行/终端略有差异，但时间、事件、参数应当一致。

---

## 0. 你会完成什么

1. 在电脑上把 xB 按键模块的例程编译、运行起来，看到“单击 / 双击 / 长按”的识别输出；
2. 通过改 5 个参数，亲眼看到每个参数对时序的影响；
3. 写一个属于你自己的 60 行小程序（`myFirstKey.c`），实现“单击翻转 LED、双击切模式、长按 1 秒复位”；
4. 把一份**属于你的副本**改好（不再改动只读的原始目录），去掉编译警告；
5. 知道把它搬到 STM32 / Keil 工程里的每一步，以及出问题时怎么查。

---

## 1. 准备

### 1.1 需要的东西

| 项目 | 说明 |
| --- | --- |
| 电脑系统 | Windows（本机验证环境） |
| 编译器 | gcc（本机用 TDM-GCC 10.3，命令 `gcc` 已在 PATH 中） |
| 终端 | CMD 或 PowerShell 均可（本文命令用 CMD 写法，Git Bash 也能直接跑） |
| 代码 | 本仓库的 `xB_V0.0.2`（只读，不要改）与 `xBGuide`（文档、例程） |

检查 gcc 是否就绪：在 CMD 输入

```bat
gcc --version
```

能打印版本号即可。若提示不是内部或外部命令，需要先安装 MinGW/TDM-GCC 并把 `bin` 目录加入 PATH（本教程不展开）。

### 1.2 目录导览

```
D:\git\ScanKey\
├─ xB_V0.0.2\              ← 项目源码（只读，不要改）
│   ├─ xB.h                接口与数据结构
│   └─ xB.c                核心实现（170 行）
└─ xBGuide\                ← 本指南的全部内容（可随意读）
    ├─ 01-quickStart.md        第一篇 快速上手与移植
    ├─ 02-principle.md         第二篇 原理与流程
    ├─ 03-lineByLine.md        第三篇 逐行代码解读
    ├─ 04-examples.md          第四篇 例程详解
    ├─ 05-stepByStep.md        第五篇 本文件
    ├─ xBGuide.html            五篇合一的网页版（双击即可看）
    ├─ svg\                    原理图（SVG）
    ├─ examples\               可编译的例程（本教程使用）
    └─ verify\                 时序验证台与截图（用于核对文档数据）
```

> 记住一个原则：**不要改 `xB_V0.0.2` 里的文件**。需要修改时，按第 6 步复制到自己的目录再改。

---

## 2. 第一步：原样编译并运行第一个例程

打开 CMD，进入例程目录：

```bat
cd /d D:\git\ScanKey\xBGuide\examples
```

编译“单键多击”例程（这一条命令把 3 个源文件一起编译）：

```bat
gcc -std=c99 -Wall exampleSingleKey.c xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleSingleKey.exe
```

编译时会看到两类警告（**可以忽略**，它们是源码自身的问题，见第四篇 §0 说明）：

```
xB.c:41:31: warning: initialization discards 'const' qualifier ...
xB.c:64:17: warning: implicit declaration of function 'printf' ...
```

运行：

```bat
exampleSingleKey.exe
```

**预期输出**（节选了关键行，`xBEventNotify-...` 是 `xB.c` 自带的调试打印）：

```
=== exampleSingleKey: 1 key (0x0001) with Click/Long/Hold/Multi ===

-- [1] power on, no key pressed for 2.7s --
xBEventNotify-117: keyVal=0, event=0, clickCnt=0
[  2560 ms] key=0x0000 event=Idel  clickCnt=0  => IDLE

-- [2] single click: press 12 ticks, release 30 ticks --
xBEventNotify-123: keyVal=1, event=1, clickCnt=1
[  3040 ms] key=0x0001 event=Click clickCnt=1  => CLICK

-- [3] double click: press/rel/press, then wait --
[  3590 ms] key=0x0001 event=Multi clickCnt=2  longMask=0x00  => DOUBLE CLICK

-- [4] triple click (all short) --
[  4290 ms] key=0x0001 event=Multi clickCnt=3  longMask=0x00  => TRIPLE CLICK

-- [5] triple click, the 2nd press is long (90 ticks) --
[  5790 ms] key=0x0001 event=Multi clickCnt=3  longMask=0x02  => TRIPLE CLICK (2nd is long)

-- [6] single long press: press 100 ticks, release 30 ticks --
[  6650 ms] key=0x0001 event=Long  clickCnt=1  => LONG
[  7090 ms] key=0x0001 event=Up    clickCnt=1  => UP
```

看到 `CLICK / DOUBLE CLICK / TRIPLE CLICK / LONG / UP` 这几行，就说明模块在你的电脑上跑通了。🎉

> 说明：例程运行不需要任何硬件——`xBPortPc.c` 模拟了“GPIO 读引脚”，用 `vXbPortPcRun()` 按 10ms 一拍推进时间。真机上只是把 `vXbPortPcRun()` 换成“定时器每 10ms 调一次 `vXB()`”。

---

## 3. 第二步：读懂每一行输出

例程自己的打印格式是：

```
[   时间 ms] key=键值 event=事件名/类型 clickCnt=连击次数  => 含义
```

| 列 | 从哪里来 | 怎么读 |
| --- | --- | --- |
| `[ 3040 ms]` | `ulXbPortPcStepGet() * 10` | 从模拟开始累积的时间（每拍 10ms） |
| `key=0x0001` | 回调参数 `uxVal` | 哪个键（或哪些键，组合键时是多 bit） |
| `event=Click` | 回调参数 `ucEvent` | `clickCnt < 2` 时是事件名；`clickCnt ≥ 2` 时显示 `Multi`（此时 `ucEvent` 是长击位掩码） |
| `clickCnt=1` | 回调参数 `ucClickCnt` | 连击次数 |
| `longMask=0x02` | 仅连击 ≥ 2 时打印 | 长击位掩码：`0x02` = 第 2 击是长击（`bit1`） |

`xBEventNotify-117: keyVal=0, event=0, clickCnt=0` 这种行是 **`xB.c` 内部自带的调试打印**，格式是 `xBEventNotify-<源码行号>`。行号对应表（详见[第四篇 §7.4](04-examples.md)）：

| 行号 | 含义 | 行号 | 含义 |
| --- | --- | --- | --- |
| 64 | 只单击键：松开 `Up` | 117 | 空闲 `Idel` |
| 70 | 不支持多击键：长按松开 `Up` | 123 | 多击延迟到期：`Click / 多击 / Up` |
| 76 | 不支持多击键：短按 `Click` | 138 | 不支持多击键：`Long` |
| 82 | 满连击数：立即多击 | 145 | 不支持多击键：`Hold` |
| 92 | 换键：先上报旧键 | 153 | 多击键第 1 击：`Long` |
| 103 | 只单击键：按下 `Click` | — | — |

**看输出时的三个换算**（10ms 一拍）：
- 单击为什么在松手后约 `220ms` 才出现？这就是 `ucClickDelayTime = 20` 拍 + 消抖 40ms。
- 长按为什么在按下约 `780ms` 时出现 `Long`？`usLongTime = 75` 拍（750ms）+ 消抖确认 40ms。
- 上电为什么 `2560ms` 有一条 `Idel`？这是模块的空闲事件（`ucReleasCnt` 到 254），不是错误。

---

## 4. 第三步：改参数，亲眼看看变化

所有实验都只改 `exampleSingleKey.c` 里 `main()` 开头这几行配置（不要动 `xB_V0.0.2` 里的文件）。每改一次，重新执行：

```bat
gcc -std=c99 -Wall exampleSingleKey.c xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleSingleKey.exe
exampleSingleKey.exe
```

只关注带 `[   xxxx ms]` 的例程输出行即可。

### 实验 A：加大消抖时间 `ucFilterTime`（3 → 10）

改动：`stExSingleCfg.ucFilterTime = 3;` → `10`。

预期（实测）：
- `[2] 单击`：`Click` 从 **3040ms → 3110ms**（慢了 70ms = 7 拍，因为确认从 5 次采样变成 12 次）。
- `[3] 双击`、`[4] 三击`：**没有任何输出**。因为确认需要 11 拍，而脚本里松开只给 5 拍、按下只给 10 拍，短于确认时间——两次按键被“消”掉了。
- `[5]` 的第 2 击按了 90 拍，仍足够长，正常报 `Long / Up`。

**结论**：`ucFilterTime` 不能大于最短的按键动作；否则单击可能丢失、连击会被并成一次（或整段消失）。

### 实验 B：加大多击延迟 `ucClickDelayTime`（20 → 60）

改动：`stExSingleCfg.ucClickDelayTime = 20;` → `60`。

预期（实测）：
- `[2] 单击` 输出消失：脚本按下 12 拍后松开只等 30 拍就进入下一段，而延迟要等 60 拍，没等到就会被接下来的按下“接上”。
- 后面的双击、三击、三击含长击、长按的按下全部被**合并成一串连击**，最终在第 8 击松手时立即上报：
  ```
  [  5460 ms] key=0x0001 event=Multi clickCnt=8  longMask=0x80
  ```
  （`0x80 = bit7`，即第 8 击是长击。）
- `[6]` 的输出没有出现：它的松手等待 30 拍同样不够 60 拍的延迟就结束了。

**结论**：`ucClickDelayTime` 必须大于“两次点击之间你允许的最长停顿”；否则会把多个独立动作当成一串连击。脚本里的各段动作是紧挨着排的，正好用来说明这一点。

### 实验 C：加大长按时间 `usLongTime`（75 → 150）

改动：`stExSingleCfg.usLongTime = 75;` → `150`。

预期（实测）：
- `[2]`、`[3]`、`[4]` 输出不变（`3040 / 3590 / 4290 ms`）。
- `[5]` 的第 2 击按了 90 拍（900ms）< 150 拍（1.5s）：不再算长击，输出从 `longMask=0x02` 变为 `longMask=0x00`。
- `[6]` 按了 100 拍 < 150 拍：不再出现 `Long / Up`，松手后按“单击”处理，输出一条 `Click`：
  ```
  [  7090 ms] key=0x0001 event=Click clickCnt=1  => CLICK
  ```

**结论**：`usLongTime` 是最短长按时长；按不够就只是单击。

### 实验 D：把一个键改成“不支持多击”（`uxCapNoMultiClick` 0x0000 → 0x0001）

改动：`stExSingleCfg.uxCapNoMultiClick = 0x0000;` → `0x0001`。

预期（实测，节选关键行）：
```
-- [2] single click --
[  2860 ms] key=0x0001 event=Click clickCnt=1  => CLICK
-- [3] double click --
[  3260 ms] key=0x0001 event=Click clickCnt=1  => CLICK
[  3410 ms] key=0x0001 event=Click clickCnt=1  => CLICK
-- [5] triple click, the 2nd press is long (90 ticks) --
[  4510 ms] key=0x0001 event=Click clickCnt=1  => CLICK
[  5300 ms] key=0x0001 event=Long  clickCnt=1  => LONG
[  5460 ms] key=0x0001 event=Up    clickCnt=0  => UP
[  5610 ms] key=0x0001 event=Click clickCnt=1  => CLICK
-- [6] single long press --
[  6650 ms] key=0x0001 event=Long  clickCnt=1  => LONG
[  6800 ms] key=0x0001 event=Hold  clickCnt=0  => HOLD
[  6910 ms] key=0x0001 event=Up    clickCnt=0  => UP
```

观察：
- 单击从 `3040ms` 提前到 `2860ms`：这类键的 `Click` 在**松手确认时立即**上报，没有 200ms 延迟；
- 双击、三击脚本各变成两次、三次独立的 `Click`（不再有 `DOUBLE CLICK` 等输出，因为例程的回调只在多击模式下打印这些）；
- 第 2 击按 900ms：按住期间 `Long`（`5300ms`），松手 `Up`（`5460ms`）；
- `[6]` 的 1 秒按住：`Long` 之后 150ms（`ucHoldTime=15` 拍）出现一次 `Hold`，再松手 `Up`。

**结论**：`uxCapNoMultiClick` 换来的是“松手即 Click + 长按 Long + 周期 Hold”，代价是没有多击。

### 实验 E：把一个键改成“只支持单击”（`uxCapOnlyClick` 0x0000 → 0x0001）

改动：`stExSingleCfg.uxCapOnlyClick = 0x0000;` → `0x0001`。

预期（实测，节选）：
```
-- [2] single click --
[  2740 ms] key=0x0001 event=Click clickCnt=1  => CLICK
[  2860 ms] key=0x0001 event=Up    clickCnt=0  => UP
-- [6] single long press: press 100 ticks --
[  5910 ms] key=0x0001 event=Click clickCnt=1  => CLICK
[  6910 ms] key=0x0001 event=Up    clickCnt=0  => UP
```

观察：
- 单击在**按下确认时**就上报（`2740ms`），松手确认时报 `Up`（`2860ms`）；不再有 `LONG / HOLD`。
- `[6]` 按住 100 拍也只会有一对 `Click / Up`（中间什么都没有），按住多久都不会有长按。
- 双击/三击脚本里出现 2 对、3 对 `Click / Up`。

**结论**：`uxCapOnlyClick` 适合“按下立即响应”的键（如电源、模式键）。

> 做完 5 个实验，请把改动还原（或者在下一步按第 6 节复制一份再改，原文件保持原样）。

---

## 5. 第四步：写你自己的第一个按键程序

我们在 `examples\` 下新建 `myFirstKey.c`（本仓库已提供，你也可以照着重新敲一遍）。功能：

| 动作 | 现象 |
| --- | --- |
| 单击 | LED 状态翻转，打印 `click LED=? mode=?` |
| 双击 | 模式 1→2→3→1，打印 `double click ...` |
| 长按 1 秒 | LED 灭、模式回 1，打印 `long -> reset ...` |

**完整代码**（`examples/myFirstKey.c`，60 余行）：

```c
#include <stdio.h>
#include <string.h>
#include "xBPortPc.h"

#define DE_MY_KEY1 (0x0001)   /* 按键 1：占 bit0 */

static stXBCfgTypes stMyCfg;  /* 按键配置 */
static stXBTypes stMyXB;      /* 按键实例 */
static uint8_t ucMyLed = 0;   /* LED 状态：0=灭，1=亮 */
static uint8_t ucMyMode = 1;  /* 模式：1~3 */

static void vMyShowState(const char * pcAction)   /* 打印当前状态 */
{
    printf("[%6lu ms] %-14s LED=%u  mode=%u\n",
           ulXbPortPcStepGet() * 10UL, pcAction, (unsigned)ucMyLed, (unsigned)ucMyMode);
}

/* 按键事件回调：所有业务都在这里分发 */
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
}

int main(void)
{
    memset(&stMyCfg, 0, sizeof(stMyCfg));
    stMyCfg.ucFilterTime = 3;            /* 消抖阈值 3 拍（30ms） */
    stMyCfg.usLongTime = 100;            /* 长按阈值 100 拍（1 秒） */
    stMyCfg.ucHoldTime = 15;
    stMyCfg.ucClickDelayTime = 20;       /* 多击延迟 20 拍（200ms） */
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
```

（为便于阅读，上面的代码精简了注释；完整的文件头、`@brief` 注释见 `examples/myFirstKey.c` 源文件。）

**编译运行**：

```bat
gcc -std=c99 -Wall myFirstKey.c xBPortPc.c ..\..\xB_V0.0.2\xB.c -o myFirstKey.exe
myFirstKey.exe
```

**预期输出**（忽略 `xBEventNotify-...` 行）：

```
=== myFirstKey: 1 key (0x0001) ===
-- [1] single click --
[   320 ms] click          LED=1  mode=1
-- [2] double click --
[   870 ms] double click   LED=1  mode=2
-- [3] long press 1.1s --
[  1980 ms] long -> reset  LED=0  mode=1
```

**逐段解释**：
1. `memset` 把配置清零后逐项赋值：**配置没有默认值，必须全部写上**（`puxReadVal`、`pvEventHandler` 绝不能为空）。
2. `stMyXB.pstXBCfg = &stMyCfg;` 把实例和配置绑在一起；其余字段为 0 表示“初始无按键、无历史”。
3. `vXbPortPcInit(&stMyXB)` 是 PC 模拟端口绑定（真机不需要这一步，直接接 GPIO 读函数）。
4. 回调里**先判 `uxClickCnt >= 2`（多击、`ucEvent` 是位掩码）**，再按 `ucEvent` 判 `Click / Long`；这是最容易写错的地方。
5. `main` 里没有“10ms 定时器”：`vXbPortPcRun(key, n)` 就是“保持这个键值 n 拍，每拍调一次 `vXB()`”。真机上由定时器/主循环替你做这件事。

**动手改一改**（建议）：
- 把 `usLongTime` 改成 60：长按阈值变 600ms，`[3]` 的 `long -> reset` 仍会出现（因为按住 1.1s），但如果你把 `[3]` 改成 `vXbPortPcRun(DE_MY_KEY1, 55)`，就不会出现了。
- 在回调里加 `else if(ucEvent == DE_XBEventUp){ ... }`，观察长按松手时 `Up` 的参数（`clickCnt=1`）。
- 把按键掩码改成 `0x0003`（两个键），体验 `if(uxVal != DE_MY_KEY1)` 这行的作用。

---

## 6. 第五步：复制一份属于你自己的代码（去掉警告）

`xB_V0.0.2` 只读。要修改（比如补 `#include <stdio.h>`、关闭调试打印），先复制出来：

```bat
cd /d D:\git\ScanKey
mkdir myKey
copy xB_V0.0.2\xB.c myKey\
copy xB_V0.0.2\xB.h myKey\
```

然后编辑 `myKey\xB.c`：

- **消除 `printf` 警告**：在 `#include "xB.h"` 下面加一行 `#include <stdio.h>`；
- **关闭调试打印**（可选）：把第 64、70、76、82、92、103、117、123、138、145、153 行共 11 处 `printf(...)` 注释掉；或者加宏控制，例如在文件顶部写 `/* #define DE_DEBUG_PRINT */` 并用 `#ifdef` 包住（需要你自行改造）；
- **消除 const 警告**（可选）：把第 41 行改为 `const stXBCfgTypes * pstXBCfg = pstXB->pstXBCfg;`。

之后编译自己的例程时，把命令里的第三个源文件换成 `..\..\myKey\xB.c` 即可。若同时替换头文件，请把 `xBPortPc.h` 里的 `#include "../../xB_V0.0.2/xB.h"` 改成 `#include "xB.h"`，并在编译命令里加上 `-I..\..\myKey`。本指南的例程保持原样，继续使用只读目录里的文件即可。

---

## 7. 第六步：搬到 STM32（CubeMX + Keil）

以下以 STM32F103 + HAL + Keil MDK 为例；其他 Cortex-M 芯片一样。

### 7.1 CubeMX 配置

1. 选好芯片，开启 `RCC`（HSE 晶振）与 `SYS`（Serial Wire 调试口）。
2. 把 4 个按键引脚（例如 `PA0~PA3`）设为 `GPIO_Input`，`Pull-up`（`Pull-up` 表示空闲高电平，按下接地变低）。
3. 配一个 **10ms** 的定时器中断（例如 TIM2：时钟 72MHz → `Prescaler = 7200-1`、`Period = 100-1` 得到 10ms），并勾选 `TIM2 global interrupt`。
4. （可选）开一个串口（USART1，115200）用于打印观察结果。
5. 生成 Keil MDK 工程。

### 7.2 把 xB 加入工程

1. 在工程目录（如 `Core\Key\`）放入从只读目录复制的 `xB.c`、`xB.h`（见第 6 步）。
2. Keil：`Project → Manage → Project Items`，在对应组里 `Add Existing Files` 加入 `xB.c`；
3. `Options for Target → C/C++`：`Include Paths` 加入 `Core\Key`；需要组合键只单击时在 `Define` 里填 `DE_OnlyClickForComb`；
4. 把 `examples\xBPortStm32.c/h` 复制进工程并加入编译（或者照它自己写一个端口文件）。

### 7.3 在 `main.c` 里接上

```c
#include "xBPortStm32.h"

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_TIM2_Init();
    MX_USART1_UART_Init();

    vXbStm32Init();                       /* 填配置、绑回调 */
    HAL_TIM_Base_Start_IT(&htim2);        /* 启动 10ms 定时器中断 */
    while(1){
        /* 主循环做别的；回调里只置标志，在这里执行耗时动作 */
    }
}

/* 10ms 定时器中断回调 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if(htim->Instance == TIM2){
        vXbStm32Scan10ms();               /* 内部只做一次 vXB(&stXbStm32XB) */
    }
}
```

把 `xBPortStm32.c` 里的 `vXbStm32OnKeyEvent()` 改成你的业务，例如：

```c
void vXbStm32OnKeyEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    if(uxVal == DE_XB_KEY1_BIT && ucClickCnt == 1 && ucEvent == DE_XBEventClick){
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);   /* KEY1 单击翻转 LED */
    }
}
```

### 7.4 验证

1. 编译下载后，上电按一下 KEY1：LED 翻转，说明 `vXB()` 正在被调用、`uxXbStm32ReadRaw()` 读到了按键。
2. 如果串口打开了，可以在回调里加一句 `printf(...)`（注意在中断里用 `printf` 要谨慎，建议置标志回主循环打印）。
3. 用示波器/逻辑分析仪看 LED 翻转时刻与松手的间隔，应约 220ms（默认多击键的 `Click` 延迟）。

### 7.5 移植时最常踩的 5 个坑

| 坑 | 现象 | 解决 |
| --- | --- | --- |
| 10ms 周期不准 | 所有时间按比例偏长/偏短 | 核对定时器 `Prescaler/Period`，或改成 1ms 中断里计 10 次再调 |
| 引脚没上拉 / 按下为高电平 | 松手时反而报按键 | 重新确认电平极性：`ReadPin()==GPIO_PIN_RESET` 才是“按下”，或把判断改成 `GPIO_PIN_SET` |
| 在中断里做耗时逻辑 | 时序乱、串口卡死 | 回调里只置标志，主循环处理（第二篇 §10.9） |
| `ucClickCntMax` 配成 9 及以上或 0 | 长击位记录异常 | 改成 2~8（第二篇 §10.2） |
| 长按要 3 秒却设 `usLongTime = 300` | 值超范围（8 位最高 255） | 改 `xB.h` 的字段类型，或调大扫描周期（不推荐） |

---

## 8. 排错速查表（PC 与真机通用）

| 现象 | 最可能的原因 | 检查方法 |
| --- | --- | --- |
| 编译报 `printf` 隐式声明 | `xB.c` 没包含 `stdio.h` | 见第 6 步补 `#include <stdio.h>` 或注释打印 |
| 编译报 `printf` 重定义/链接错误 | 用了 Keil AC5 未开 C99 + 指定初始化 | 改为逐项赋值（像 `xBPortStm32.c` 那样） |
| 运行后一个事件都没有 | `vXB()` 没被周期调用；`puxReadVal` 恒返回 0；`uxCapOnlyClick` 等掩码写错位 | 在 `puxReadVal()` 里打断点/打印返回值 |
| 按下没反应，松开才有 `Click` | 键是默认“多击键”或 `NoMultiClick` 键，这属正常 | 见[事件矩阵](#sec-matrix) |
| 单击没有、只有双击有 | 两次按下间隔太短，被当成双击 | 或 `ucClickDelayTime` 配得太小/太大 |
| 一直收不到 `Hold` | 该键不在 `uxCapNoMultiClick` 中 | 把键的 bit 或进去 |
| 长按 1 秒没有 `Long` | `usLongTime` 设得太大，或按的时间不够 | 对照 `F + L` 公式（第二篇 §8） |
| 组合键按下同时报单键和组合键 | 两键不是同一拍按下 | 同时按；或应用层按时间戳去重 |
| 手动改 `xB.c` 后编译不生效 | 改的是只读目录里的文件，编译用的是副本（或相反） | 核对编译命令里的路径 |
| 事件偶发重复/跳变 | 硬件抖动过大，或扫码周期不稳 | 加大 `ucFilterTime`；保证 10ms 稳定调用 |

---

## 9. 下一步

- 把 4 个例程都跑一遍：[第四篇 §2~§5](04-examples.md)。
- 想深入“为什么时序是这样”的，看[第二篇 §4~§7](02-principle.md)与 `svg\` 里的时序图。
- 想逐行对照源码，看[第三篇](03-lineByLine.md)。
- 写自己工程时，记得**只读目录不能改**；改副本，并保留本指南的目录以便回查。

祝你按键调试顺利！

---

*本指南由 5 篇 Markdown 合并生成网页版 `xBGuide.html`，图片为原 `svg\` 目录下的 SVG 文件。*
