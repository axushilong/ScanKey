# xB_V0.0.3 修改说明（CHANGELOG）

> 基线：`xB_V0.0.2`（`xB.h` 143 行 / `xB.c` 170 行）
> 本次只修改 `xB.h`、`xB.c` 两个文件，放在 `xB_V0.0.3/`；`xB_V0.0.2/` 未改动。
> 对外 API、结构体成员与顺序、事件码、参数语义均未变化（新增 5 个范围宏），应用层代码不用改即可替换。

| 项目 | v0.0.2 | v0.0.3 |
| --- | --- | --- |
| 文件 | xB.h 143 行 / xB.c 170 行 | xB.h 157 行 / xB.c 212 行 |
| 文件编码 | GBK | **UTF-8 无 BOM**（遵循《编码规范.md》） |
| 换行符 | CRLF | CRLF |
| 编译（gcc `-std=c99 -Wall -Wextra`） | 6 类警告 | **0 警告 0 错误**（默认宏、`-DDE_OnlyClickForComb` 均验证） |

---

## 一、修复内容（5 项）

### 1. 换键时“先上报旧键”的键值被新键覆盖（逻辑错误）

**v0.0.2（`xB.c` 第 90~93 行）**

```c
uiEvent = (pstXB->ucClickCnt >= 2) ? pstXB->ucMultiClickEvent : DE_XBEventClick;
pstXB->uxNotifyValue = uxCurVal;    /* 第 91 行：先把键值改成了新键 */
printf(...);
pstXBCfg->pvEventHandler(pstXB->uxNotifyValue, uiEvent, pstXB->ucClickCnt); /* 第 93 行：回调拿到新键值 */
```

**v0.0.3（`xB.c` 第 128~137 行）**：删掉提前赋值，先回调旧键、再统一在分支末尾 `pstXB->uxNotifyValue = uxCurVal;` 记录新键；调试打印改在回调前、打印旧键值。

**实测对照**（10ms/拍，`xBGuide/verify/verifyTimelineV003.c`）

| 场景（拍号） | v0.0.2 回调收到 | v0.0.3 回调收到 |
| --- | --- | --- |
| 按住 0x0001，不松手变成 0x0003（324 拍） | `Click 0x0003 cnt=1`（旧键丢失） | `Click 0x0001 cnt=1` ✔ |
| 同上松开后（362 拍） | `Click 0x0003 cnt=1` | `Click 0x0003 cnt=1`（不变） |
| 先按 0x0001 再加 0x0002 形成 0x0005（开宏，489 拍） | 两条 `Click 0x0005` | `Click 0x0001` + `Click 0x0005` ✔ |
| 0x0001 滑到 0x0002（394 拍） | `Click 0x0002 cnt=1` | `Click 0x0001 cnt=1` ✔ |

> 公开场景 A~F 的整段回归 diff 只有上表 3 处键值差异（489 / 324 / 394 拍），其余逐行一致。

### 2. 配置参数越界钳制（防状态机异常）

`vXB()` 入口读取配置后自动钳制到合法范围（宏在 `xB.h` 第 31~35 行，代码在 `xB.c` 第 71 行起）：

| 参数 | 合法范围 | 越界处理 | v0.0.2 的异常表现 |
| --- | --- | --- | --- |
| `ucClickCntMax` | 2 ~ 8 | <2 取 2，>8 取 8 | 实测 0：多击键的 Click/多击全部丢失且计数累加；实测 1：每次按压上报 `event=0, cnt=1` 的畸形事件；9：第 8 击不立即上报，第 9 击长击位溢出（推演） |
| `ucClickDelayTime` | 0 ~ 253 | >253 取 253 | 实测 255：单击/多击全部丢失，计数跨次累积，第 729 拍误报 `event=0x50, cnt=8` |
| `ucHoldTime` | 1 ~ 255 | 0 取 1 | 0 与 1 行为等价（每拍一次 Hold），钳制只为明确语义 |
| `usLongTime` | 2 ~ 255 | 0/1 取 2 | 0/1 时 `usPressCnt` 从 1 起递增，`==` 判断永不成立，Long 永不触发（推演） |

新增宏：`DE_XBClickCntMin`、`DE_XBClickCntMax`、`DE_XBDelayTimeMax`、`DE_XBHoldTimeMin`、`DE_XBLongTimeMin`。

**实测（v0.0.3，Scene G1~G5）**

| 场景 | 配置 | v0.0.3 实测结果 |
| --- | --- | --- |
| G1 | `ucClickCntMax = 0` | 钳为 2；双击在第 329 拍（第 2 击松开确认）立即上报 `Multi(0x0001, 0, 2)` |
| G2 | `ucClickCntMax = 1` | 钳为 2；结果同 G1（329 拍 `Multi(0, 2)`） |
| G3 | `ucClickCntMax = 9` | 钳为 8；8 连击在第 379 拍立即上报 `Multi(0, 8)` |
| G4 | `ucClickDelayTime = 255` | 钳为 253；单击在第 565 拍上报 `Click(0x0001, 1)`，第 566 拍上报 `Idel`（不再被 Idel 抢先清掉） |
| G5 | `ucHoldTime = 0` | 钳为 1；NoMultiClick 键 Long@363、Hold 364~369 每拍一次、Up@374 |

### 3. 保持松开分支：多击延迟判定优先于 Idle，且仅无待上报点击时才报 Idle

- v0.0.2 的顺序：先判 `ucReleasCnt == 254` → 报 `Idel`（上报节点会把 `ucClickCnt`、`ucMultiClickEvent` 清 0），再判多击延迟 → `ucClickDelayTime ≥ 254` 时多击/单击被 Idel 清掉（见上 G4）。
- v0.0.3（`xB.c` 第 150~168 行，关键判定在第 154~167 行）：先判 `ucClickCnt > 0 && ucReleasCnt >= ucClickDelayTime && ucClickCnt < ucClickCntMax` → 上报单击/多击/Up；`else if (ucReleasCnt == 254)` → 报 `Idel`；否则 `goto _LabelXBEnd`。
- 常规配置（`ucClickDelayTime ≤ 253`）的时序与 v0.0.2 完全一致（回归验证）。

### 4. 编译与代码清理

| 位置 | v0.0.2 | v0.0.3 |
| --- | --- | --- |
| `xB.c` 顶部 | 11 处 `printf` 无声明 | 补 `#include <stdio.h>` |
| `vXB()` 内配置指针 | `stXBCfgTypes *`（丢弃 const） | `const stXBCfgTypes *` |
| 局部事件变量 | `uint32_t uiEvent;`（未初值、传给 `uint8_t` 形参） | `uint8_t ucEvent = DE_XBEventIdel;` |
| 函数注释 | 无 | `ucIsOnlyClick()`、`vXB()` 补 Doxygen 中文注释 |

其余原有注释与逻辑（含被注释掉的旧代码）保持原样。

### 5. `usPressCnt` 回绕导致 `Long` 重复上报（再次检测发现，已修）

- `stXBTypes.usPressCnt` 是 `uint16_t`；多击键按住期间第 173~174 行每拍 `++`，超过 65535 拍（10ms 一拍约 655 秒）后回绕，再次经过 `usLongTime` 时（`usPressCnt == usLongTime`，第 191~198 行）会**第二次上报 `Long`**（`ucClickCnt == 1` 的单次按压长按）。
- 实测（Scene H9：按住 0x0001 共 66000 拍）：修复前 `Long` 出现在第 378 拍与第 65914 拍（两次）；修复后只在第 378 拍出现一次。
- v0.0.3 改为饱和计数：

```c
if(pstXB->usPressCnt < 0xFFFFu){ /* 饱和计数, 防止 uint16 回绕后 Long 重复触发 */
    pstXB->usPressCnt++;
}
```

- 其它按键类型不受影响：NoMultiClick 键每轮 Hold 把 `usPressCnt` 重置为 `usLongTime`，不会到 0xFFFF；OnlyClick 键按住不递增。

---

## 二、未改动的部分（保持与 v0.0.2 兼容）

- 结构体成员、事件宏、回调签名、参数含义不变；`stXBTypes` 布局不变（ABI 兼容）。
- 阈值语义与全部时序公式不变（公共场景 A~F 回归逐行一致）。
- `Idel` 仍是 254 拍硬编码（`ucReleasCnt` 到 254 上报一次，之后不重复）；`usLongTime` 仍是 `uint8_t`（最长 255 拍 = 2.55s）。
- `Idel` 事件的键值仍是上次的 `uxNotifyValue`；多击键仍没有 Hold；`ucReleasCnt` 等计数器上限不变。
- 11 处 `xBEventNotify-...` 调试打印保留（行号随代码变化）。

---

## 三、验证记录

| 项目 | 方式 | 结果 |
| --- | --- | --- |
| 编译 | `gcc -std=c99 -Wall -Wextra -c xB_V0.0.3/xB.c`（默认宏 / `-DDE_OnlyClickForComb`） | 0 警告 0 错误 |
| 公共场景回归 | `verify/verifyTimelineV003.c` 输出 vs `verify/outDefault.txt`、`outComb.txt`（v0.0.2） | A~F 仅 3 行差异（均为旧键键值修正），其余一致 |
| 修复场景 | `verifyTimelineV003.c` 的 Scene G1~G5 | 见上表 |
| 边界与极限 | `verifyTimelineV003.c` 的 Scene H1~H9 | 见下表 |
| 例程冒烟 | `xBGuide/examples` 五个例程改为 include v0.0.3 重编译运行 | `exampleSingleKey`、`exampleHoldRepeat`、`myFirstKey`、`exampleAppliance` 输出与 v0.0.2 完全相同；`exampleComboKey` 先后按场景在 3660ms 由“两条 COMBO click”变为 `KEY1 click` + `COMBO click`，其余一致 |

**边界与极限场景（Scene H，v0.0.3 实测）**

| 场景 | 内容 | 实测结果 |
| --- | --- | --- |
| H1 | 合法下限配置 `filter0 / long2 / hold1 / delay0 / max2`（多击键） | 单击、双击、长按输出正常；`delay=0` 时在松开确认拍上报；`long=2` 时按住 2 拍即 `Long` |
| H2 | NoMultiClick 键 + `long2 / hold1` | `Long@302`，`Hold` 每拍（303~309），松手 `Up@311` |
| H3 | `ucClickCntMax=2` 三击（press10/rel5×3） | 第 2 击松手确认 329 拍 `Multi(0x0001, 0, 2)`；第 3 击单独成串，362 拍 `Click(0x0001, 1)` |
| H4 | 0x0001 → 0x0003 → 0x0001 滑动后松开 | 依次 `Click(0x0001)@319`、`Click(0x0003)@334`、`Click(0x0001)@367`（键值全部正确） |
| H5 | 0x0003 → 0x0001（松开一键）→ 松开 | `Click(0x0003)@314`、`Click(0x0001)@342` |
| H6 | 每拍 0x0001/0 交替抖动 60 拍，再空闲 300 拍 | 无任何按键事件，仅 `Idel@316` |
| H7 | 单击 → 空闲 → 再单击 | `Click@332`、`Idel@566`、`Click@642` |
| H8 | `usLongTime=0`（钳为 2）多击键 | `Long@305`、`Up@334` |
| H9 | 多击键按住 66000 拍 | `Long` 仅一次（`@378`），回绕重复已消除 |

复现方法：

```bat
cd xBGuide\verify
gcc -std=c99 -Wall -Wextra verifyTimelineV003.c -o verifyTimelineV003.exe
verifyTimelineV003.exe
gcc -std=c99 -Wall -Wextra -DDE_OnlyClickForComb verifyTimelineV003.c -o verifyTimelineV003Comb.exe
verifyTimelineV003Comb.exe
```

---

## 四、如何使用

1. 用 `xB_V0.0.3/xB.h`、`xB_V0.0.3/xB.c` 替换工程里的 v0.0.2 同名文件即可，应用层不用改。
2. v0.0.3 的源文件是 **UTF-8 无 BOM**（v0.0.2 是 GBK）；若 Keil 里注释显示乱码，把编辑器编码切到 UTF-8 即可，不影响编译。
3. `xBGuide` 下的 5 篇解读文档与 `xBGuide.html` 描述的是 **v0.0.2**（含其行号与 `ucClickCntMax` 取 0/1 的异常说明）；v0.0.3 的行为差异以本文件为准（例如换键分支从 v0.0.2 的第 87~97 行变为 v0.0.3 的第 128~137 行；参数越界已被钳制）。
