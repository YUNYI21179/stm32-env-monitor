# 工作日志

> 由实现方对话维护。每次开工前写「计划」，收工写「结果」。
> **决策必须写理由**，否则审查方无法判断你是否选错了路。

---

## 模板（复制这段往下面追加）

```
## YYYY-MM-DD  M?

**计划**
- 目标：
- 步骤：
- 怎么验证：

**结果**
- 实际做了什么：
- 验证证据：（编译是否通过 / 串口输出 / 波形或现象）
- 遇到的问题：
- 下一步：
```

---

## 2026-10-22  准备

**计划**
- 建立协作机制、仓库结构与文档

**结果**
- 完成：README（硬件清单 / 开发环境 / M0-M6 进度表）、`docs/` 收入项目指令与外设清单、`docs/COLLAB.md` 协作协议
- 环境确认：STM32CubeIDE 2.0.0 已装（`C:\ST\STM32CubeIDE_2.0.0`），无 Keil
- 当前状态：M0 未开始
- 下一步：明天开工做 M0

---

## 2026-11-27  方案制定

**计划**
- 制定从当前进度到 12/31 开源的学习执行方案

**结果**
- 完成：`docs/学习执行方案.md`（阶段划分、视频映射、四周日程、三层验收、防低效六条）
- 关键发现（初版判断错误，当日已推翻）：曾误判本机无 Keil，实则 Keil MDK 5.24a **标准版**（`C:\keil5`，TOOL_VARIANT=mdk_std，无 32KB 限制），STM32F1 DFP 2.2.0 已装，StdPeriph V3.5.0 已有
- 决策：走 Keil + 标准库，与教程完全对齐，代码可逐行对照（方案 §0）；CubeIDE 保留但不用于本项目
- 另一缺口：江协教程无 DHT11 章节，M3 需按数据手册独立完成，安排在第 2 周
- 当前状态：M0 仍未开始，今晚 19:30 起按方案执行
- 下一步：M0 建工程 + 点灯 + 串口打印 `hello`

---

## 2026-12-01  准备（M0 骨架导入）

**计划**
- 不重做 M0 工程搭建。本地已有可用工程 `C:\yunyi\project\Test`（Keil + StdPeriph V3.5.0，已含 LED / OLED 驱动），直接导入仓库
- 学习路线调整：放弃"顺序看教程"，改为需求驱动 + 卡点定点查对应片段。理由：M0/M1/M2 的产物已存在，重刷视频收益接近零；而项目里技术含量最高的 DHT11 教程本来就没有，必须脱离教程。**关键约束：不跳"编译过→下载成→现象对"的闭环验证，只跳视频**

**结果**
- 已复制 `Start/`、`Library/`、`Hardware/`、`User/`、`project.uvprojx`、`project.uvoptx` 到 `firmware/`
- 未复制 `Objects/`（20MB 编译产物）、`Listings/`、`DebugConfig/`、`*.uvguix.*`，已在 `.gitignore` 排除
- 工程内引用均为 `.\Start\`、`.\Library\` 相对路径，目录层级保持一致，**无需修改 uvprojx 文件引用**
- 已知缺陷（导入时即存在，待修）：
  1. `User/main.c` 第 2 行 `#include "Delay.h"`，但全盘无 `Delay.c/h` → 编译必然失败
  2. `User/main.c` 第 7 行 `OLED_Init;` 缺括号。C 语法合法（表达式语句），编译能过但函数不被调用 → 屏幕不亮
- **未验证**：编译、下载、屏幕现象均未执行，需在 Keil 内手动完成
- 下一步：补 Delay 模块 + 修括号 → 编译下载 → 屏上出 'a'，才算 M0/M1/M2 通过

---

## 2026-12-01  方案改版（同日第二条）

**计划**
- 用户决定彻底放弃跟教程，执行方案改为"直接上手项目，哪里不懂再查"
- 需要重写方案正文，并把 README 的环境与进度状态同步过来

**结果**
- `docs/学习执行方案.md` 整体重写。改的是什么：
  - 删掉 §1「课程与项目绑定」整章（50 集取用清单、必看 11 集、跳过章理由）——路线变了，这些全部失效
  - §2 逐日表从"P 集 → 产出"改为"功能 → 现象验收"，日期按功能重排：M4 提前（12/02-12/06），M3 独占一周（12/07-12/13），M5、M6 顺延
  - §3 每日流程删掉"看一集视频"时段，改为"写→编译→下载→观察"+"先定位再查"
  - §5 规则 2 由「单次视频不超过 1 集」替换为「只跳视频，不跳验证」
  - §1.2 新增三档信息源优先级：头文件 > RM0008 > datasheet > 网络文章
  - §1.4 新增「C 语言这条线不能跟着跳」——跳教程的真实代价在这里，用三个自检动作替代课程
- 保留不变：§0 环境核查、§4 三层验收（现象/理解/提交）、§6 追踪方式、§7 落后处理（M3 仍不可砍）
- README 同步：开发环境 CubeIDE → Keil MDK 5.24a；M0/M1/M2 状态改「进行中」；目录结构展开 firmware 子目录；进展记录加 12/01

**决策理由（为什么 M4 仍排在 M3 前面）**
原方案的理由是"先验证课程→项目这条路通"，改版后这个理由不成立。新理由是技术依赖：DHT11 全程靠串口打印 0/1 判断时序，串口必须先通；M4 顺带把 USART 和 ADC 一起做掉。**如果没有串口，M3 读不出数据时只能盲猜。**

**下一步**
- 今晚：Delay 模块 + 修 `OLED_Init` 括号 → 屏出 'a'
- 明天：USART1 + printf 重定向，为 M4/M3 铺路

---

## 2026-12-01  方案重做（同日第三条）

**原因**
- 同日第二条产出的是"学习方案的项目驱动版"，视角仍是学习的：验收问题、防低效规则、卡点处理。用户要的是**项目施工图**——接什么线、分几个模块、接口长什么样、按什么顺序交付。方向理解偏了，重做。

**结果**
- 删除 `docs/学习执行方案.md`（`git rm`，历史仍可查），新建 `docs/项目执行方案.md`
- 核对 `firmware/Hardware/` 现有代码，得出的事实（引脚表据此重排，不是凭空的）：
  - OLED 已实占 **PB8=SCL、PB9=SDA**，软件 I2C 模拟，8 个显示函数齐全（Init/Clear/ShowChar/ShowString/ShowNum/ShowSignedNum/ShowHexNum/ShowBinNum）
  - `LED.c`、`LED.h` 均为 **0 字节空文件**
  - `Delay.c/h` 完全不存在
  - `User/main.c` 第 7 行 `OLED_Init;` 缺括号
- 引脚分配：PA9/PA10 串口、PA11 DHT11、PA0/PA1 双 ADC、PB0/PB1 按键、PB5 蜂鸣器、PC13 状态灯、PB6/PB7 编码器（可选）。PA13/PA14 留给 SWD
- 新增 `App/` 层（sensor / ui），现有工程只有 User + Hardware 两层
- 模块接口在方案 §3.3 定死函数签名，实现自己写

**与上一版的取舍**
- 保留：三层验收（现象/理解/提交）作为交付判据、B5 DHT11 独占一周、M 编号体系
- 去掉：逐日学习时段、信息源优先级、防低效规则、C 语言补法——这些是学习管理，不属于项目文档
- 新增：接线表、模块接口、主循环结构、调试手段优先级、风险应对

**下一步**
- 12/01 晚 B1：写 Delay + LED 驱动 + 修括号 → 屏出 'a'，PC13 一秒闪

---

## 2026-12-01  B1 实现（Delay + LED）

**计划**
- 按 `项目执行方案.md` §4 B1：Delay 模块、LED 驱动、修 `OLED_Init` 括号
- 验证方式：命令行调用 UV4 编译，确认 0 Error

**结果**
- `Hardware/Delay.c/h`：`Delay_us` 用 DWT 周期计数器（72MHz，1 计数 = 1/72μs），`Delay_ms` 循环调 us，`Delay_GetTick` 由 SysTick 1ms 中断累加
- `Hardware/LED.c/h`：PC13 推挽输出，低电平点亮，提供 On/Off/Toggle
- `User/main.c`：修 `OLED_Init;` → `OLED_Init();`；屏显 "B1 OK"/"Delay / LED"，主循环 500ms 翻转 LED
- `User/stm32f10x_it.c`：`SysTick_Handler` 内调 `Delay_TickHandler()`
- `project.uvprojx`：注册 `Delay.c`、`Delay.h` 到 Hardware 组
- **编译验证通过**：`UV4.exe -b`，0 Error 0 Warning，Code=2240 RO-data=1788 RW-data=28 ZI-data=1636
- **未验证**：屏显示与 LED 闪烁需上板确认，编译通过不等于现象对

**踩坑**
- 首次编译报 `identifier "DWT" is undefined`（3 处）。根因：本地 `Start/core_cm3.h` 是 CMSIS 1.30（2011 版），只定义了 `CoreDebug`，没有 `DWT_Type` 结构体，`DWT->CYCCNT` 写法无效
- 修法：在 Delay.c 内按 Cortex-M3 固定地址自行声明 `0xE0001000 + 0x00(CTRL) / 0x04(CYCCNT)`，**不改库文件**，避免影响其他模块和后续库升级
- 加了一条自检：`Delay_Init` 里校验 CYCCNT 是否真的在走，若停摆则降级为空循环延时，防止 `while` 死等导致程序挂死

**决策理由**
- us 延时为什么用 DWT 而不是 SysTick：SysTick 已被 1ms 中断占用，`Delay_us` 若反复重配 LOAD/VAL 会打乱中断节奏，两者互相破坏
- `Delay_ms` 为什么循环调 us：`SysTick->LOAD` 是 24 位，72MHz 下最多 233ms，一次装载 500ms 会被截断

**下一步**
- 上板：Keil 编译下载，确认屏出 "B1 OK"、PC13 一秒一闪
- 通过后进 B2：USART1 + printf 重定向

---

## 2026-12-01（补）　练习工程：按键 / 光敏 / ADC

**说明**：`Test` 是从江协模板起的**练习工程**，用来快速验证外设写法，验证通过后再迁进 `firmware` 主线。当天已由 `C:\yunyi\project\Test` 移至 `C:\yunyi\STM32\Project\Test`。

**计划**
- 在练习工程里串起 LED、按键、光敏、ADC，OLED 同时显示原始值与换算电压
- 验证方式：命令行 `UV4.exe -b` 编译，确认 0 Error

**结果**
- 沿用模板：LED（PA1/PA2）、Key（PB1/PB11）、OLED（PB8/PB9 软件 I2C）
- 新增 `Buzzer.c`、`LightSensor.c`（教程版本）、`ADC.c`（自实现）
- `main.c` 主循环：`ADC_Read(ADC_Channel_0)` → 毫伏换算 → OLED 三行显示 `raw` / `mV` / `DO`
- ADC 关键配置：APB2 同时开 GPIOA 与 ADC1；`RCC_ADCCLKConfig(RCC_PCLK2_Div6)` 把 ADCCLK 压到 12MHz（器件上限 14MHz）；PA0 配 `GPIO_Mode_AIN`（不用 `IN_FLOATING`，AIN 会切断数字输入通路）；单次、非扫描、软件触发、右对齐、采样 55.5 周期；使能后**必须**走完复位校准 + 校准两步
- **编译验证通过**：0 Error 0 Warning，Code=2924 RO-data=1788 RW-data=8 ZI-data=1632（21:02）
- **未验证**：上板现象 —— OLED 是否正常显示、ADC 读数是否随遮光变化，均无证据
- `Serial.c` 21:17 已建但为空文件，串口尚未开始

**踩坑**（过程见 `docs/TROUBLESHOOTING.md` 001–003）
- 001 调用 `LED_Init` 却未 include `LED.h` → 编译期未定义标识符
- 002 链接期 3 个 `L6218E`：`LED.c` 从教程拷贝、保留了 2023 年的时间戳，Keil 增量编译判定「未修改」而跳过，链接到早先的空 `led.o`
- 003 按键要按十几次才响应：`while` 里两次调用 `Key_GetNum()`，第二次把第一次的键码覆盖成 0

**决策理由**
- 毫伏换算先强转 `uint32`：`4095 × 3300 = 13513500` 超出 `uint16` 上限 65535，不转换会溢出成乱数
- 采样时间选 55.5 周期：光敏经 10k 分压后等效内阻大，采样保持电容充电慢，时间短了读数偏低且抖动
- 变量声明全部放在函数外：Keil 默认 C89，函数中途声明变量会报错
- 主循环 200ms 轮询而不是中断：当前只做单点采集；接上按键后要改成时间片，否则 `Delay_ms` 会阻塞按键响应

**下一步**
- 上板确认 ADC 读数随光照变化、OLED 三行显示正常
- 打通 `Serial.c`：USART1 + printf 重定向，为 `firmware` 的 B2 铺路

---

## 2026-12-02　串口 / DHT11 集成与首次下载

**计划**
- 打通 USART1 + printf 重定向，串口输出光照采样值
- 接入 DHT11，OLED 分两页显示光照与温湿度，加阈值报警
- 验证方式：编译 0 Error，下载到板

**结果**
- `Serial.c/h`：USART1 115200 8N1，`fputc` 重定向 printf；返回 `ch` 表示成功、`EOF` 表示失败
- `DHT11.c/h`：单总线接 PA11；起始信号后加两级诊断（拉低后读回引脚电平、释放后检测上拉是否恢复）；retry 上限 1000 次约 1ms；返回值 0=成功、1=起始失败、2=校验失败；校验失败时不改写温湿度，保留上一帧旧值
- `main.c`：OLED 两页显示（KEY1 翻页）、阈值报警、串口输出 `raw` / `mV`、`Cnt` 五圈分频实现 DHT11 的 1 秒采样周期
- **编译验证**：19:52 全量编译，0 Error 0 Warning，Code=4324 RO-data=1788 RW-data=36 ZI-data=1028，生成 `project.hex`
- **下载验证**：19:39 `flash.log` 记录 `Erase Done. Programming Done. Verify OK. Application running ...`
- **未验证**：串口实际输出内容、OLED 两页显示、DHT11 读数是否正确，均无记录
- `.vscode/` 下新增 `keil.ps1`、`tasks.json`、`c_cpp_properties.json`、`settings.json`，可在 VS Code 内调 Keil 编译 —— 属工具配置，非功能推进

**踩坑**
- 10:21 下载失败，原始报错：`Error: Flash Download failed  -  Target DLL has been cancelled`（存于 `.vscode/keil_build.log`）。**排查过程与解决方案：待补充**
- `DHT11.c` 内含起始信号两级诊断代码，但当日是否实际遇到读数失败、诊断输出是什么，无记录：**待补充**
- 详细排障见 `docs/TROUBLESHOOTING.md` 004

**决策理由**
- `printf` 必须 `#include <stdio.h>`，否则报隐式声明警告
- 串口换行用 `\r\n`，部分串口助手只认 `\n` 不会回到行首
- OLED 初始化后延时 100ms，等 SSD1306 上电稳定，否则可能黑屏
- 报警恢复正常时用空格重画标记位，OLED 不会自动擦除上一帧字符
- DHT11 不能每圈都读：最小采样周期 1 秒，主循环 200ms，故用 `Cnt` 计满 5 圈再读

**下一步**
- 上板抓取串口输出，确认 `raw` / `mV` 与 DHT11 的 `start` 返回值
- 确认 DHT11 读数合理后，把 `FakeTemp` / `FakeHumi` 改名，消除变量名与实际来源的歧义
