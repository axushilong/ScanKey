# 第四篇　应用场景参考例程 {#doc4}

> 本篇给出 4 个可直接在电脑上编译运行的完整例程（位于 `xbGuide/examples/`），以及 1 个 STM32 HAL 移植端口参考。例程代码遵循项目的编码规范（匈牙利命名、Doxygen 中文注释、`DE_` 宏前缀等），并在 PC 上用 gcc 实测通过。
> 配套文件：`examples/xBPortPc.c/h`（PC 模拟端口）、`examples/exampleSingleKey.c`、`examples/exampleHoldRepeat.c`、`examples/exampleComboKey.c`、`examples/exampleAppliance.c`、`examples/xBPortStm32.c/h`。

---

## 0. 例程总览

| 例程 | 文件 | 演示内容 | 按键配置 |
| --- | --- | --- | --- |
| 例程一 | `exampleSingleKey.c` | 单键：单击 / 双击 / 三击 / 三击含第 2 击长按 / 长按 | 默认（支持多击） |
| 例程二 | `exampleHoldRepeat.c` | 两个键：单击开关机、长按后 Hold 每 100ms 连发调节亮度 | `uxCapNoMultiClick = 0x0003` |
| 例程三 | `exampleComboKey.c` | 组合键（KEY1+KEY2=0x0003）同时按与先后按，对比开宏/不开宏 | 编译加 `-DDE_OnlyClickForComb`（另有对照） |
| 例程四 | `exampleAppliance.c` | 综合“台灯面板”：电源键（单击/长按/Hold）、功能键（单击/双击/三击）、组合键恢复出厂 | `uxCapNoMultiClick = 0x0001` + 开宏 |
| 移植参考 | `xBPortStm32.c/h` | STM32 HAL 读 4 个 GPIO 拼位掩码、初始化、10ms 扫描 | 全部默认支持多击 |

**运行环境**：Windows + gcc（本机为 TDM-GCC 10.3）。在 `xbGuide/examples` 目录下编译，下面每条命令都包含原项目文件 `../../xB_V0.0.2/xB.c`。

> 编译时 `xB.c` 会输出一些警告（`printf` 隐式声明、丢弃 `const`），这是源码本身的问题，不影响运行，详见[第二篇 §10.5~10.6](#sec-known)。

---

## 1. 公共模拟端口 `xBPortPc`

真实工程里“读键值”是读 GPIO；在电脑上我们用软件注入一个键值。`xBPortPc.c/h` 提供了这个模拟端口：

| 函数 | 作用 |
| --- | --- |
| `void vXbPortPcInit(stXBTypes * pstXB)` | 绑定按键实例、清零模拟状态 |
| `void vXbPortPcSetRaw(uxWide_t uxVal)` | 设置当前原始键值（下一次运行前生效） |
| `uxWide_t uxXbPortPcReadRaw(void)` | 读回调，注册到 `stXBCfgTypes.puxReadVal` |
| `void vXbPortPcRun(uxWide_t uxVal, uint16_t usTicks)` | 以 `uxVal` 保持 `usTicks` 拍（每拍 10ms），每拍调一次 `vXB()` |
| `unsigned long ulXbPortPcStepGet(void)` | 已经过的拍数（×10 即毫秒） |

关键实现只有三行（`xBPortPc.c`）：

```c
for(usIdx = 0; usIdx < usTicks; usIdx++){
    uxXbPortPcRaw = uxVal;        /* 这一拍读到的键值 */
    vXB(pstXbPortPcXB);           /* 调一次核心函数 */
    ulXbPortPcStep++;
}
```

例程里所有“按 10 拍、松 30 拍”都是通过 `vXbPortPcRun()` 推进的；在真机上把这一步换成“每 10ms 调用一次 `vXB()`”即可。

---

## 2. 例程一：单键的单击 / 双击 / 三击 / 长按

**文件**：`examples/exampleSingleKey.c`

**场景**：一个按键 `0x0001`，默认支持多击（两个能力掩码都是 0），识别：
- 单击、双击、三击（全部短击）、三击（第 2 击长击）、单次长按（先 `Long` 后 `Up`）。

**配置**：

```c
stExSingleCfg.ucFilterTime = 3;           /* 消抖阈值 3 拍 */
stExSingleCfg.usLongTime = 75;            /* 长按 750ms */
stExSingleCfg.ucHoldTime = 15;            /* 本组键没有 NoMultiClick，Hold 不生效 */
stExSingleCfg.ucClickDelayTime = 20;      /* 多击延迟 200ms */
stExSingleCfg.ucClickCntMax = 8;          /* 最多 8 连击 */
stExSingleCfg.uxCapOnlyClick = 0x0000;
stExSingleCfg.uxCapNoMultiClick = 0x0000;
stExSingleCfg.puxReadVal = uxXbPortPcReadRaw;
stExSingleCfg.pvEventHandler = vExSingleKeyOnEvent;
```

**回调（核心判断顺序）**：

```c
static void vExSingleKeyOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    if(ucClickCnt >= 2){
        /* 多击：ucEvent 是长击位掩码，不是事件码 */
        if(ucClickCnt == 2 && ucEvent == 0x00)      { /* 双击 */ }
        else if(ucClickCnt == 3 && ucEvent == 0x00) { /* 三击，全短 */ }
        else if(ucClickCnt == 3 && ucEvent == 0x02) { /* 三击，第 2 击长按 */ }
    }else if(ucEvent == DE_XBEventClick){ /* 单击 */ }
    else if(ucEvent == DE_XBEventLong)  { /* 长按到达阈值 */ }
    else if(ucEvent == DE_XBEventHold)  { /* 本键不会出现 */ }
    else if(ucEvent == DE_XBEventUp)    { /* 长按后松开 */ }
    else if(ucEvent == DE_XBEventIdel)  { /* 空闲 */ }
}
```

**模拟脚本**（`main` 中依次执行）：上电空闲 2.7s → 单击 → 双击 → 三击 → 三击含第 2 击长按 → 单次长按。

**编译与运行**：

```bat
cd xBGuide\examples
gcc -std=c99 -Wall exampleSingleKey.c xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleSingleKey.exe
exampleSingleKey.exe
```

**实际输出（节选，去掉部分内部调试行）**：

```
=== exampleSingleKey: 1 key (0x0001) with Click/Long/Hold/Multi ===

-- [1] power on, no key pressed for 2.7s --
[  2560 ms] key=0x0000 event=Idel  clickCnt=0  => IDLE

-- [2] single click: press 12 ticks, release 30 ticks --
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

**要点**：
- 单击要等松手后约 220ms 才上报（多击延迟）；双击/三击也一样，等最后一次松手后 220ms。
- 三击里的长击不是单独的事件，而是 `ucEvent` 的 `bit1 = 1`（`0x02`）。
- 长按（第 1 击）会先上报 `Long`，松手后再上一次 `Up`。
- 上电 2.56s 左右那条 `Idel` 不是毛病，是空闲事件（见[第一篇 §9 Q7](01-quickStart.md)）。

---

## 3. 例程二：Hold 连发（音量/亮度加减）

**文件**：`examples/exampleHoldRepeat.c`

**场景**：两个按键“亮度加 `0x0001`”“亮度减 `0x0002`”都配成**不支持多击**：
- 短按松手 → `Click`：`KEY_UP` 切换电源，`KEY_DOWN` 只打印；
- 按住到 600ms 阈值（实测约 630ms 出现 `Long`）→ 提示“进入连续调节”；
- 之后每 100ms → `Hold`：亮度 ±5；
- 松手 → `Up`：保存亮度。

**配置**：

```c
stExHoldCfg.ucFilterTime = 3;
stExHoldCfg.usLongTime = 60;              /* 600ms 长按 */
stExHoldCfg.ucHoldTime = 10;              /* 100ms 连发间隔 */
stExHoldCfg.ucClickDelayTime = 20;        /* 对 NoMultiClick 键不生效 */
stExHoldCfg.ucClickCntMax = 8;
stExHoldCfg.uxCapOnlyClick = 0x0000;
stExHoldCfg.uxCapNoMultiClick = 0x0003;   /* bit0、bit1 两个键都不支持多击 */
```

**回调**：

```c
if(ucEvent == DE_XBEventClick){          /* 短按松手瞬间 */
    if(uxVal == DE_EX_KEY_UP)   ucExHoldPower = (ucExHoldPower == 0 ? 1 : 0);
}else if(ucEvent == DE_XBEventLong){     /* 按到 600ms，提示进入调节 */
}else if(ucEvent == DE_XBEventHold){     /* 之后每 100ms 一次：亮度 ±5 */
}else if(ucEvent == DE_XBEventUp){       /* 长按后松手：保存 */
```

**实际输出（节选）**：

```
-- [2] KEY_UP short click: toggle power --
[  2860 ms] KEY_UP   click -> power=1

-- [3] KEY_UP hold 120 ticks: Long at 600ms, then Hold every 100ms, Up on release --
[  3650 ms] key=0x0001 long  -> start repeat adjust
[  3750 ms] key=0x0001 hold  -> brightness=55
[  3850 ms] key=0x0001 hold  -> brightness=60
[  3950 ms] key=0x0001 hold  -> brightness=65
[  4050 ms] key=0x0001 hold  -> brightness=70
[  4150 ms] key=0x0001 hold  -> brightness=75
[  4260 ms] key=0x0001 up    -> stop adjust, save brightness=75

-- [4] KEY_DOWN hold 70 ticks: brightness down, Up on release --
[  5050 ms] key=0x0002 long  -> start repeat adjust
[  5160 ms] key=0x0002 up    -> stop adjust, save brightness=75
```

**要点**：
- 只有把键放进 `uxCapNoMultiClick`，才会有 `Hold`；默认的“支持多击”键长按只有一次 `Long`。
- `Hold` 的 `clickCnt` 是 0（`Long` 上报时计数已被清 0），业务里用 `uxVal` 区分哪个键即可。
- 第一次 `Hold` 在 `Long` 之后 `ucHoldTime` 拍（100ms），之后每 100ms 一次；`[4]` 按住 70 拍（700ms）：`Long` 在按下后约 630ms 触发，之后只剩约 70ms，不足一个 `Hold` 周期（100ms），所以只看到 `Long` 和 `Up`。

**编译**：

```bat
gcc -std=c99 -Wall exampleHoldRepeat.c xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleHoldRepeat.exe
```

---

## 4. 例程三：组合键（KEY1 + KEY2）

**文件**：`examples/exampleComboKey.c`

**场景**：`KEY1 = 0x0001`、`KEY2 = 0x0002`、组合键 `0x0003`。组合键要做“恢复出厂/关机”这类**按下即响应**的动作，所以开启 `DE_OnlyClickForComb`：按下确认即 `Click(0x0003)`，松开确认即 `Up(0x0003)`，无长按、无多击。

**编译（必须带 `-DDE_OnlyClickForComb`）**：

```bat
gcc -std=c99 -Wall -DDE_OnlyClickForComb exampleComboKey.c xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleComboKey.exe
```

> 宏必须对 `xB.c` 生效：`ucIsOnlyClick()` 在 `xB.c` 里判断这个宏。在应用文件里自己 `#define` 没用；用编译选项 `-D`（Keil 在“Options for Target → C/C++ → Define”里加），或者取消 `xB.h` 第 24 行的注释。

**回调**：

```c
if(uxVal == DE_EX_COMBO){
    if(ucEvent == DE_XBEventClick)      { /* 恢复出厂 */ }
    else if(ucEvent == DE_XBEventUp)    { /* 松手 */ }
    return;
}
if(uxVal == DE_EX_KEY1 && ucEvent == DE_XBEventClick && ucClickCnt == 1){ /* 单键功能 */ }
if(uxVal == DE_EX_KEY2 && ucEvent == DE_XBEventClick && ucClickCnt == 1){ /* 单键功能 */ }
```

**开宏后的实际输出**：

```
-- [2] KEY1 single click --
[  3040 ms] KEY1 click -> mute on/off

-- [3] KEY1+KEY2 pressed at the same time (0x0003) for 10 ticks, release --
[  3160 ms] COMBO KEY1+KEY2 click -> factory reset
[  3260 ms] COMBO KEY1+KEY2 up

-- [4] KEY1 first, then add KEY2 -> 0x0003, release (staggered) --
[  3660 ms] COMBO KEY1+KEY2 click -> factory reset
[  3660 ms] COMBO KEY1+KEY2 click -> factory reset
[  3760 ms] COMBO KEY1+KEY2 up

-- [5] KEY1+KEY2 held 90 ticks (combo has no long press), release --
[  4060 ms] COMBO KEY1+KEY2 click -> factory reset
[  4960 ms] COMBO KEY1+KEY2 up
```

**不开宏时的对照输出**（去掉 `-DDE_OnlyClickForComb` 重新编译运行）：

```
-- [3] KEY1+KEY2 pressed at the same time (0x0003) for 10 ticks, release --
[  3440 ms] COMBO KEY1+KEY2 click -> factory reset

-- [4] KEY1 first, then add KEY2 -> 0x0003, release (staggered) --
[  3660 ms] COMBO KEY1+KEY2 click -> factory reset
[  3940 ms] COMBO KEY1+KEY2 click -> factory reset

-- [5] KEY1+KEY2 held 90 ticks (combo has no long press), release --
[  5140 ms] COMBO KEY1+KEY2 up
```

**要点**：
- **开宏**：组合键按下确认立刻 `Click`（`[3]` 段的 `3160ms` 就是按下确认时刻），松开确认立刻 `Up`（`3260ms`）；按住 900ms 也只有 `Click` + `Up`。
- **不开宏**：组合键退化成“普通多击键”：`Click` 在松手 220ms 后上报（`3440ms` 是松手后延迟），长按还会先出 `Long`（本回调没打印所以只看到 `Up`）。
- **先后按（第 [4] 节）** 开宏时会在同一毫秒上报两条相同的 `Click(0x0003)`：第一条来自“先上报旧键”的分支（该分支先改了键值再回调，属于源码已知问题），第二条才是组合键本身的 `Click`。**建议组合键两个键同时按下**；无法保证时在回调里对“同一次触发”去重（例如用时间戳/标志位）。
- 组合键（开宏）不会让单键失效：`KEY1` 还是“支持多击”的键，单击在松手 220ms 后上报（`3040ms`）。

---

## 5. 例程四：综合应用——“台灯控制面板”

**文件**：`examples/exampleAppliance.c`

**场景**：

| 按键 | 值 | 配置 | 功能 |
| --- | --- | --- | --- |
| `KEY_PWR` | `0x0001` | NoMultiClick | 单击：开关机；长按到 600ms 阈值（实测约 630ms）：进入调光；按住期间 `Hold` 每 100ms 亮度 +5；长按松手 `Up`：保存 |
| `KEY_FN` | `0x0002` | 支持多击 | 单击：切换模式 1→2→3；双击：闪烁开关；三击（全短击）：恢复默认亮度/模式/闪烁 |
| `KEY_PWR + KEY_FN` | `0x0003` | 组合键（开宏） | 按下即 `Click`：恢复出厂（关机、亮度 50、模式 1、闪烁关） |

**配置**：

```c
stExAppCfg.ucFilterTime = 3;
stExAppCfg.usLongTime = 60;                 /* 长按 600ms */
stExAppCfg.ucHoldTime = 10;                 /* Hold 100ms */
stExAppCfg.ucClickDelayTime = 20;
stExAppCfg.ucClickCntMax = 8;
stExAppCfg.uxCapOnlyClick = 0x0000;
stExAppCfg.uxCapNoMultiClick = DE_APP_KEY_PWR;  /* 只有电源键不支持多击 */
```

**回调的两条关键判断**：

```c
/* 1. 组合键优先判断：开宏后它只有 Click / Up 两种事件 */
if(uxVal == DE_APP_COMBO){ ... return; }

/* 2. KEY_FN 是多击键：ucClickCnt >= 2 时 ucEvent 是位掩码 */
if(ucClickCnt >= 2){
    if(ucClickCnt == 2 && ucEvent == 0x00)      { /* 双击 */ }
    else if(ucClickCnt == 3 && ucEvent == 0x00) { /* 三击全短 → 恢复默认 */ }
    else { /* 三击里含长击：打印忽略，不执行动作 */ }
}
```

**编译与运行**：

```bat
gcc -std=c99 -Wall -DDE_OnlyClickForComb exampleAppliance.c xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleAppliance.exe
exampleAppliance.exe
```

**实际输出（完整，已去掉内部调试行）**：

```
=== exampleAppliance: lamp panel demo (KEY_PWR + KEY_FN + COMBO) ===

-- [1] idle --

-- [2] KEY_PWR click -> power on --
[  2860 ms] PWR click -> toggle power      power=1 bright= 50 mode=1 blink=0

-- [3] KEY_PWR hold 110 ticks -> dimming (Hold every 100ms), release saves --
[  3650 ms] PWR long  -> enter dimming
[  3750 ms] PWR hold  -> bright +5         power=1 bright= 55 mode=1 blink=0
[  3850 ms] PWR hold  -> bright +5         power=1 bright= 60 mode=1 blink=0
[  3950 ms] PWR hold  -> bright +5         power=1 bright= 65 mode=1 blink=0
[  4050 ms] PWR hold  -> bright +5         power=1 bright= 70 mode=1 blink=0
[  4160 ms] PWR up    -> save bright       power=1 bright= 70 mode=1 blink=0

-- [4] KEY_FN click -> mode next --
[  4640 ms] FN click  -> mode next         power=1 bright= 70 mode=2 blink=0

-- [5] KEY_FN double click -> blink toggle --
[  5190 ms] FN double -> blink toggle      power=1 bright= 70 mode=2 blink=1

-- [6] KEY_FN triple click -> restore default (bright/mode/blink) --
[  5890 ms] FN triple -> restore default   power=1 bright= 50 mode=1 blink=0

-- [7] KEY_FN triple click with 2nd press long -> ignored (mask=0x02) --
[  7390 ms] FN multi -> ignored            clicks=3 mask=0x02

-- [8] COMBO KEY_PWR+KEY_FN -> factory reset --
[  7510 ms] COMBO -> factory reset         power=0 bright= 50 mode=1 blink=0

-- [9] KEY_PWR click -> power on again --
[  7930 ms] PWR click -> toggle power      power=1 bright= 50 mode=1 blink=0

-- [10] KEY_PWR click -> power off --
[  8250 ms] PWR click -> toggle power      power=0 bright= 50 mode=1 blink=0
```

**要点**：
- 同一个回调里同时处理**三种按键类型**：组合键（`0x0003`）、NoMultiClick 键（`KEY_PWR`）、多击键（`KEY_FN`）。分流靠的是 **`uxVal` + `ucClickCnt` + `ucEvent`** 三者组合。
- `KEY_PWR` 是 NoMultiClick 键：单击 `Click` 在**松手确认**时上报（所以 `2860ms` 是松手时刻），长按期间 `Long → Hold×N → Up` 顺序固定。
- `KEY_FN` 的三击必须检查 `ucEvent == 0x00`（全短击）才执行恢复默认；`0x02`（第 2 击长）被有意忽略，演示了位掩码的用法。
- 组合键（`0x0003`）在本例程里用“两个键同时按下”触发（`vExAppTap(DE_APP_COMBO, 10, 20)`）；若实际是先后按下（先 `KEY_PWR` 再补 `KEY_FN`），会出现同一拍两条 `Click`（见例程三要点）。

---

## 6. STM32 HAL 移植端口参考

**文件**：`examples/xBPortStm32.c`、`examples/xBPortStm32.h`（未参与 PC 编译，仅作模板，已做语法检查）。

**硬件假设**：`KEY1~KEY4` 接 `PA0~PA3`，按下接地、内部上拉（CubeMX 把 4 个引脚设为 `GPIO_Input` + `Pull-up`）。

**读函数**（把 4 个引脚拼成 `bit0~bit3`）：

```c
uxWide_t uxXbStm32ReadRaw(void)
{
    uxWide_t uxVal = 0;

    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET) uxVal |= DE_XB_KEY1_BIT;
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_RESET) uxVal |= DE_XB_KEY2_BIT;
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2) == GPIO_PIN_RESET) uxVal |= DE_XB_KEY3_BIT;
    if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_3) == GPIO_PIN_RESET) uxVal |= DE_XB_KEY4_BIT;
    return uxVal;
}
```

**初始化与扫描**：

```c
void vXbStm32Init(void)
{
    memset(&stXbStm32Cfg, 0, sizeof(stXbStm32Cfg));
    stXbStm32Cfg.ucFilterTime = 3;
    stXbStm32Cfg.usLongTime = 75;
    stXbStm32Cfg.ucHoldTime = 15;
    stXbStm32Cfg.ucClickDelayTime = 20;
    stXbStm32Cfg.ucClickCntMax = 8;
    stXbStm32Cfg.uxCapOnlyClick = 0x0000;
    stXbStm32Cfg.uxCapNoMultiClick = 0x0000;
    stXbStm32Cfg.puxReadVal = uxXbStm32ReadRaw;
    stXbStm32Cfg.pvEventHandler = vXbStm32OnKeyEvent;

    memset(&stXbStm32XB, 0, sizeof(stXbStm32XB));
    stXbStm32XB.pstXBCfg = &stXbStm32Cfg;
}

void vXbStm32Scan10ms(void)   /* 每 10ms 调一次 */
{
    vXB(&stXbStm32XB);
}
```

**怎么得到 10ms 节拍**（三选一）：

1. **定时器中断**：CubeMX 配一个 10ms 更新事件的定时器（例如 TIM2 预分频后 10ms），在 `HAL_TIM_PeriodElapsedCallback()` 里调用 `vXbStm32Scan10ms()`。
2. **SYSTICK 计数**：在 `SysTick_Handler`（1ms）里对 10 计数，计满调用一次。
3. **主循环软定时**：主循环里用 `HAL_GetTick()` 判断每 10ms 调用一次（**要求主循环不阻塞**；不要用 `HAL_Delay(10)` 循环，`HAL_Delay` 会阻塞）。

注意：
- 在中断里调用 `vXB()` 时，回调 `vXbStm32OnKeyEvent()` 也在中断上下文执行，**不要在里面调用 `HAL_Delay`、串口阻塞发送等耗时操作**，置个标志交给主循环处理。
- 同一组按键只在一个地方调用 `vXB()`；不要中断和主循环各调一次。

---

## 7. 常用改写片段

### 7.1 增加一个按键

1. 在 `uxXbStm32ReadRaw()` 里为新按键增加一个 bit（例如 `0x0010`）；
2. 若新按键要“不支持多击”，把该 bit 或进 `uxCapNoMultiClick`；要“只支持单击”，或进 `uxCapOnlyClick`；
3. 在 `pvEventHandler` 里按 `uxVal` 增加一个分支。

### 7.2 修改长按时间

改 `usLongTime`（单位：拍，10ms 一拍）。例如 2 秒 → `200`。⚠ 类型是 `uint8_t`，最大 255（2.55s）；再长要修改 `xB.h` 第 70 行的类型。

### 7.3 “长按 2 秒关机”的最简写法

把电源键放进 `uxCapNoMultiClick`，设 `usLongTime = 200`，回调里：

```c
if(uxVal == KEY_PWR && ucEvent == DE_XBEventLong){ vPowerOff(); }
```

（NoMultiClick 键的长按 `Long` 在按住到阈值时立即上报，松手还会收到一次 `Up`，可按需忽略。）

### 7.4 关闭 `xB.c` 内部的调试打印

`xB.c` 里 11 处 `printf` 分别在第 64、70、76、82、92、103、117、123、138、145、153 行。量产时可在你工程的副本中把这 11 行注释掉，或加上 `#include <stdio.h>` 并重定向输出。它们的格式是：

```
xBEventNotify-<行号>: keyVal=<键值>, event=<事件码或位掩码>, clickCnt=<连击次数>
```

行号含义：64 → OnlyClick 松开 Up；70 → NoMultiClick 长按松开 Up；76 → NoMultiClick 短按 Click；82 → 满连击立即多击；92 → 换键先报旧键；103 → OnlyClick 按下 Click；117 → Idel；123 → 多击延迟到期上报；138 → NoMultiClick 的 Long；145 → Hold；153 → 多击键第 1 击 Long。

### 7.5 回调里只置标志、主循环处理

```c
static volatile uint8_t ucKeyEventFlag = 0;

void vXbOnEvent(uxWide_t uxVal, uint8_t ucEvent, uint8_t ucClickCnt)
{
    /* 只做记录，耗时逻辑交给主循环 */
    ucKeyEventFlag = 1;
}
```

（注意：多击事件与 `Click` 共用 `ucEvent` 的语义，实际工程建议把 `uxVal/ucEvent/ucClickCnt` 复制到一个小 FIFO 或变量里再处理，避免只存标志丢信息。）

### 7.6 在 C89 老编译器上初始化结构体

头文件示例用了 `.field = value` 的指定初始化（C99）。若编译器不支持，改为逐项赋值（`xBPortStm32.c` 就是这样写的）。

---

## 8. 编译与清理

```bat
cd xBGuide\examples

gcc -std=c99 -Wall exampleSingleKey.c  xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleSingleKey.exe
gcc -std=c99 -Wall exampleHoldRepeat.c xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleHoldRepeat.exe
gcc -std=c99 -Wall -DDE_OnlyClickForComb exampleComboKey.c    xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleComboKey.exe
gcc -std=c99 -Wall -DDE_OnlyClickForComb exampleAppliance.c   xBPortPc.c ..\..\xB_V0.0.2\xB.c -o exampleAppliance.exe
```

- 不带 `-DDE_OnlyClickForComb` 编译 `exampleComboKey.c` 可以对照“不开宏”的行为。
- `xBPortStm32.c` 不参与上述编译，它需要一个 STM32 HAL 工程。
- 生成的 `.exe` 只是 PC 演示产物，提交代码时可删。

---

**下一篇**：[第五篇　新手指南：从零把项目跑起来](05-stepByStep.md) — 一步一步的实操教程（含预期输出与排错）。
