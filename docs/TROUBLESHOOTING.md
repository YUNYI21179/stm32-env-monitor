# 排障记录（Troubleshooting Log）

> 用途：沉淀真实踩坑过程，作为面试「你遇到什么问题、怎么解决」的素材。
> 与 `WORKLOG.md` 分工：WORKLOG 记「做了什么、进度到哪」；本文件记「为什么错、怎么查出来的」。
>
> **记录规则（三条）**
> 1. **记定位过程，不记操作步骤。** 「我用 fromelf 看了 led.o 的符号表，只有 7 个符号」有价值；「我点了 Rebuild 按钮」没有价值。
> 2. **必留原始报错文本**，不要改写或概括。面试官会追问错误码。
> 3. **判据：这一段能不能扛住三个连续的「为什么」。** 能，就写；不能（比如打错一个字），不写。
>
> 不记录：错别字、缩进、点哪个按钮、花了多少分钟。
> **自 004 起字段统一为**：问题背景 / 具体表现 / 排查过程 / 采用的解决方案 / 最终结果（与前三条的 现象 / 定位 / 根因 / 修复 / 通用结论 一一对应）。信息不全写「待补充」，不推断、不编造。

---

## 001　2026-12-01　编译期：标识符未声明

**工程**：`C:\yunyi\project\Test`（Keil MDK 5.24 + ARMCC V5.06）

**现象**
`main.c` 里调用 `LED_Init();` 报红色波浪线，提示标识符未定义。同一文件的 `Key_Init()`、`OLED_Init()` 正常。

**定位**
1. 读 `main.c` 头部：`#include` 了 `Delay.h`、`OLED.h`、`Key.h`，**没有** `LED.h`。
2. 排除工程配置问题：
   - `project.uvprojx` 的 Hardware 组已包含 `LED.c` / `LED.h`；
   - C/C++ 的 Include Paths 含 `.\Hardware`。
3. 交叉验证：`Key_Init` 不报错、`LED_Init` 报错，两者唯一差异就是是否 include 了对应头文件。

**根因**
编译器在 `main.c` 这个编译单元里看不到 `LED_Init` 的**声明**（函数定义在 `LED.c`）。C 语言按编译单元独立编译，声明缺失即报未定义标识符，与函数是否已经实现无关。

**修复**
`main.c` 增加 `#include "LED.h"`。

**通用结论**
模块化写外设驱动时，头文件是「对外契约」。`.c` 提供实现，`.h` 提供声明，调用方必须 include 后者。文件加进了工程 ≠ 编译单元能看见它的符号。

---

## 002　2026-12-01　链接期：Undefined symbol（Keil 增量编译时间戳陷阱）

**现象**
编译通过，链接阶段报三条：

```
Error: L6218E: Undefined symbol LED_Init  (referred from main.o).
Error: L6218E: Undefined symbol LED1_ON   (referred from main.o).
Error: L6218E: Undefined symbol LED1_OFF  (referred from main.o).
```

但 `Hardware/LED.c` 里这三个函数定义完整、拼写一致。

**关键判断：错误码属于链接期，不是编译期**
`referred from main.o` 说明 `main.o` 引用了这些符号，但没有任何目标文件提供定义。问题不在 `main.c`，在 `LED.c` 到底有没有被编译进去。

**定位**
1. 看 `Objects/led.o` 符号表：
   `fromelf.exe --text -s led.o` → 符号表只有 7 个符号，全是文件和 BuildAttributes，**没有一个函数符号**。说明这是个空目标文件。
2. 看 `Objects/led.d`（依赖列表）：
   只有一行 `.\objects\led.o: Hardware\LED.c`，没有列出任何头文件。而 `key.d`、`main.d` 都列了几十个头文件 —— 说明编译 `led.c` 那一刻，文件里没有任何 `#include`，即当时是空文件。
3. 对比时间戳，发现决定性证据：

   | 对象 | 时间戳 |
   |---|---|
   | `Hardware/LED.c` | 2023-10-19 16:21 |
   | `Objects/led.o` | 2026-12-01 14:21 |

**根因**
`LED.c` 是从教程资料目录直接拷进工程的，Windows 复制会保留源文件的修改时间。Keil 的增量编译只比较「源文件 mtime > 目标文件 mtime」，2023 年比 2026 年旧，于是判定「未修改，跳过编译」，链接时拿到的是早先编译空文件留下的空 `led.o`。

**修复**
更新源文件时间戳后执行 **Rebuild all**（不是 Build）：
`uv4.exe -r project.uvprojx -o build.txt`
结果：0 Error 0 Warning，`led.o` 从 4428 字节变为 383876 字节，`project.axf` 正常生成（Code=1976 RO=268 RW=4 ZI=1636）。

**通用结论**
1. **L6218E = 符号没进链接，不等于函数没写。** 先查目标文件是否存在、是否为空、符号表里有没有。
2. 从外部拷贝 `.c/.h` 进 Keil 工程后，**第一次必须 Rebuild all**。增量编译依赖时间戳，而拷贝操作会破坏时间戳的可信度。
3. 排查手段可迁移：`.d` 文件看依赖是否正常展开、`.o` 符号表看目标文件是否空壳、`--text -s` 看 ELF 结构。

---

## 003　2026-12-01　逻辑：按键要按很多次才响应

**现象**
KEY1（PB1）控制 LED1 正常；KEY2（PB11）控制 LED2，要反复按十几次才偶尔生效一次。

**错误代码**
```c
while (1)
{
    KeyNum = Key_GetNum();
    if (KeyNum == 1) { LED1_Turn(); }
    KeyNum = Key_GetNum();        // ← 第二次读取，覆盖上面的键码
    if (KeyNum == 2) { LED2_Turn(); }
}
```

**时序分析**
`Key_GetNum()` 是阻塞式实现：读到低电平后延时 20ms 消抖，再 `while(读==0)` 死等松手，最后返回键码。

按 KEY2 时：
1. 第一次调用：检测到 PB11=0 → 消抖 → 等松手 → 返回 `2`，`KeyNum = 2`
2. `if (KeyNum == 1)` 不成立，跳过
3. 第二次调用：**此时已经松手**，读到高电平 → 返回 `0`，`KeyNum` 被改写为 0
4. `if (KeyNum == 2)` 不成立 → LED2 不动作

**为什么偶尔能成功**
松手瞬间按键弹片回弹抖动，若第二次调用恰好仍读到 0，会重新走一遍消抖+等松手逻辑并返回 2。抖动是随机的，因此表现为「按十几次中一次」。

**为什么 KEY1 看起来正常**
KEY1 的返回值在第一次调用后立即被 `if (KeyNum == 1)` 用掉了；随后被覆盖成 0 已不影响结果。同一个 bug，只在后一个判断上暴露。

**修复**
只读一次，条件判断全部基于这一份快照：
```c
while (1)
{
    KeyNum = Key_GetNum();
    if (KeyNum == 1) { LED1_Turn(); }
    if (KeyNum == 2) { LED2_Turn(); }
}
```
编译结果：0 Error 0 Warning（Code=2028）。**逻辑修复待上板复测确认。**

**通用结论**
1. **输入只采样一次，存成局部快照，后续所有判断只用快照。** 不要在多个分支之间重复读硬件 —— 每次读都可能返回新值，且会覆盖上一次的结果。
2. 「一个键好用一个键失灵」往往不是两处 bug，是同一处 bug 的暴露顺序不同。定位时不要分开查。
3. 阻塞式按键函数（等松手）意味着长按不会连发，也无法与其他任务并发 —— 后续上 RTOS 或需要长按/连击时，必须改成状态机 + 定时扫描的非阻塞写法。

---

## 004　2026-12-02　下载：Flash Download failed / Target DLL has been cancelled

**问题背景**
串口与 DHT11 集成完成，准备首次把 `Test` 工程下载到板验证。环境：Keil MDK 5.24a、ST-Link、工程路径 `C:\yunyi\STM32\Project\Test`。

**具体表现**（原始报错，存于 `.vscode/keil_build.log`）
```
Load "C:\\yunyi\\STM32\\Project\\Test\\Objects\\project.axf"
Error: Flash Download failed  -  Target DLL has been cancelled
Flash Load finished at 10:21:43
```

**排查过程**
**待补充。** 当天没有留下任何排查记录。已知的文件改动：11:31 修改 `project.uvprojx.bak` 与 `project.sct`，19:32 修改 `project.uvoptx`；但无法确认这些改动是否针对本次下载失败，故不作为结论。

**采用的解决方案**
**待补充。** 无记录。

**最终结果**
同日 19:39 下载成功，原始日志（存于 `flash.log`）：
```
Load "C:\\yunyi\\STM32\\Project\\Test\\Objects\\project.axf"
Erase Done.Programming Done.Verify OK.Application running ...
Flash Load finished at 19:39:39
```
19:52 全量编译再次通过：0 Error 0 Warning，Code=4324 RO-data=1788 RW-data=36 ZI-data=1028，生成 `project.hex`。

**通用结论**
**待补充。** 根因未确认，不写可迁移结论。

---

## 待补充素材方向

- I2C/OLED 通信失败（无应答、波形对齐、地址错误）
- 串口乱码（波特率误差、时钟源配置错误）
- 定时器中断周期不准（预分频/重装值计算、时钟树理解错误）
- 掉电/复位后状态丢失
