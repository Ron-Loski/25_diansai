# MCU 实时 IIR → SPI → FPGA/DAC904 第一阶段：AI 交接文档

> 2026-07-14 链路更新：实时协议已改为每个样点一个15-bit字
>（bit14为偶校验，bit13:0为DAC码），SPI2为18.75 MHz，因此仍保持
> 1.25 MS/s。下文中旧的37.5 MHz双字/序号头描述仅作为历史记录。

> 本文用于把当前工程完整交接给下一个 AI。请先完整阅读，再修改代码。本文从用户提出“开始下一个任务：信号发生器输出 1 kHz～50 kHz、步长 200 Hz、2 Vpp 正弦波给 MCU”开始，记录方案判断、已经完成的实现、测试结果、当前上板现象、已修复问题和后续工作。

## 1. 用户最初目标

用户原始意图可整理为：

1. 信号发生器产生频率 `1 kHz～50 kHz`、步长 `200 Hz`、约 `2 Vpp` 的正弦信号。
2. MCU 已经能够学习一个未知 RLC 滤波电路，并识别滤波器类型/拟合连续传递函数。
3. 学习结束后，MCU把学到的连续模型离散化成二阶 IIR。
4. MCU实时采集信号发生器输出，对采样点执行旁路或IIR运算。
5. MCU把每个最终输出采样点送给FPGA。
6. FPGA把MCU处理后的点送给DAC904，输出“经过未知RLC等效IIR处理”的波形。
7. 第一阶段只验证数学和实时数据通路；暂不做测频、锁相、相位预测或固定延迟补偿。

目标数据通路为：

```text
信号源 → ADC1 → STM32H7二阶IIR → SPI DMA → FPGA → DAC904
```

这里的“信号源”必须在实时仿真阶段持续给MCU ADC1提供信号。它可以是独立信号发生器，也可以是工程已有、在SPI流启动前已经设好频率并持续输出的AD9833。DAC904在实时阶段已经被用作最终输出，不能同时假定同一个DAC904既提供输入信号又提供IIR输出。

## 2. 方案判断：为什么不用原230400 UART逐点发送

目标实时采样率最终定为 `1.25 MS/s`，每个DAC样点至少需要14 bit。即使不考虑帧头和校验，原 `230400 baud` UART也远远不够：

```text
14 bit × 1.25 MS/s = 17.5 Mbit/s（还未计算UART起止位和协议开销）
```

因此逐点UART不可行。第一阶段改用同步SPI：

- SPI时钟：`37.5 MHz`
- 每个样点：两个15-bit字，共30个时钟
- 样点率：`37.5 MHz / 30 = 1.25 MS/s`
- TIM3触发ADC：`240 MHz / 192 = 1.25 MS/s`

这样ADC生产速率和SPI消费速率严格一致。

## 3. 仓库、分支和提交状态

工程根目录：

```text
D:\diansai2025\25_diansai_filter_type_detection_base
```

FPGA工程：

```text
D:\diansai2025\25_diansai_filter_type_detection_base\FPGA_sendwave
```

MCU工程：

```text
D:\diansai2025\25_diansai_filter_type_detection_base\Project
```

原远程基线：

```text
origin/codex/fpga-filter-type-detection
commit 190ff17  FPGA实现滤波器类型判断
```

当前本地分支：

```text
codex/mcu-iir-spi-stream-stage1
```

关键提交：

```text
63e9c86  feat: stream MCU IIR samples to FPGA over SPI
c87df18  fix: preserve non-study serial commands
```

当前分支尚未推送到远程。不要推到 `main/master`，除非用户明确要求。

### 当前工作树注意事项

在写本文时，用户打开/构建过Keil，工作树里出现了大量Keil自动生成文件改动，包括 `.o`、`.d`、`.map`、`.dep`、`.uvoptx`、`.uvguix` 等，还包括Keil可能重新写入的 `Project.uvprojx`。这些不是本文创建前的源码提交状态。

下一个AI必须：

1. 先运行 `git status --short`。
2. 不要直接执行 `git reset --hard`、`git checkout -- .` 或大范围清理。
3. 以提交 `c87df18` 作为已确认源码基线。
4. 对用户/Keil产生的未提交文件逐项判断，避免覆盖用户正在使用的工程配置。

## 4. 硬件接线

引脚依据：

```text
FPGA_sendwave\开拓者FPGA开发板IO引脚分配表.xlsx
工作表：IO引脚列表
相关区域：A192:D196
```

实际接线：

| STM32H7 | FPGA | 功能 |
|---|---|---|
| PB10 / SPI2_SCK | E6 | 37.5 MHz SPI时钟 |
| PB15 / SPI2_MOSI | D5 | SPI数据 |
| PD5 / USART2_TX或GPIO | A8 | 学习阶段UART TX；实时阶段SPI CS_N |
| GND | GND | 必须共地 |

其他重要引脚：

- USART1文本控制口：MCU `PB14=TX`、`PA10=RX`，`230400 8N1`。
- USART2原来向FPGA A8发送7字节DDS控制帧；实时流启动后，PD5暂时从USART2_TX切换为GPIO输出CS_N。
- SPI2与已有AD9833共用PB10/PB15。实时流期间代码把AD9833的 `PE15/FSYNC` 保持高电平，避免AD9833误接收SPI数据。

## 5. SPI协议

SPI参数：

```text
Master       STM32H7 SPI2
Slave        FPGA
Mode         2（CPOL=1，CPHA=1EDGE）
First bit    MSB
Word width   15 bit
SCK          37.5 MHz
CS           低电平保持整个实时流
```

每个DAC样点发送两个15-bit字：

```text
Word0 = 7-bit标记0x55 + 8-bit序号
Word1 = 1-bit偶校验位 + 14-bit最终DAC码
```

偶校验规则：Word1全部15 bit异或结果必须为0。

序号每点递增，`0xFF → 0x00`自然回卷。

FPGA行为：

- 标记或校验错误：保持上一有效DAC点，增加帧错误计数。
- 序号不连续：增加序号错误计数，但接受当前有效帧，并从当前序号重新同步。
- 收到第一帧有效数据后进入实时流模式。
- CS释放后退出流模式，恢复原DDS输出。
- 流模式超过约2 ms没有新有效帧：输出安全中点 `8192`，保持故障状态直到CS释放。
- FPGA错误计数目前只存在内部信号，没有通过MISO或UART读回。上板查看需SignalTap或后续增加读回接口。

## 6. MCU实现

主要新增文件：

```text
Project/Core/Inc/filter_emulation.h
Project/Core/Src/filter_emulation.c
Project/MDK-ARM/Project_stage1.sct
Project/Tests/test_filter_emulation_reference.py
```

### 6.1 运行模式

```c
FILTER_EMULATION_STOPPED = 0
FILTER_EMULATION_BYPASS  = 1
FILTER_EMULATION_IIR     = 2
```

含义：

- `STOPPED`：SPI实时流停止，FPGA使用原DDS输出。
- `BYPASS`：ADC1采到什么，MCU按电压映射后就发送什么，不执行IIR。
- `IIR`：只对交流分量执行学习模型对应的二阶IIR。

### 6.2 ADC和DMA

- ADC1输入仍是工程原ADC1通道，MCU引脚为 `PC0 / ADC1_INP10`。
- 实时模式：ADC1独立模式、循环DMA、256个 `uint16_t` 样点。
- 半缓冲：128点，对应 `128 / 1.25 MHz = 102.4 μs`。
- 完整缓冲：256点，对应 `204.8 μs`。
- TIM3实时ARR设为191，即240 MHz/192=1.25 MHz触发率。
- 停止实时流后恢复原学习配置：TIM3约1 MHz、双ADC同步、一次性DMA。

DMA回调：

```text
HAL_ADC_ConvHalfCpltCallback → FilterEmulation_ADC_HalfComplete
HAL_ADC_ConvCpltCallback     → FilterEmulation_ADC_Complete
HAL_ADC_ErrorCallback        → FilterEmulation_ADC_Error
HAL_SPI_ErrorCallback        → FilterEmulation_SPI_Error
```

### 6.3 固定256点延迟

启动后先让ADC填满并处理完整256点缓冲，然后才拉低CS并启动SPI循环DMA。因此输入和输出之间固定增加：

```text
256 / 1.25 MS/s = 204.8 μs
```

之后ADC和SPI使用对应的半缓冲乒乓运行：SPI读取一半时，CPU处理并更新另一半。

### 6.4 IIR数学

学习模块原来得到连续二阶模型。执行 `EmulateIIR` 时调用：

```c
Math_DiscretizeTransferModel(1250000.0f)
```

使用双线性变换并在特征频率预畸变。离散分母做Jury稳定性检查。模型无效或离散后不稳定时拒绝启动。

实时滤波器使用双精度Direct Form II Transposed：

```text
y  = B0*x + S1
S1 = B1*x - A1*y + S2
S2 = B2*x - A2*y
```

系数 `B0/B1/B2/A1/A2` 已从 `float` 改为 `double`，以减轻1.25 MHz采样率下极点靠近单位圆造成的精度问题。

### 6.5 电压处理和DAC标定

代码参数：

```text
ADC参考电压      3.3 V
ADC满量程码      4095
输入偏置         1.0 V
输出偏置         1.0 V
DAC允许范围      0～2.4 V
DAC零端标定码    8339
DAC顶端标定码    15955
```

处理步骤：

```text
ADC码 → 输入电压 → 减1 V得到交流分量
交流分量 → BYPASS或IIR
结果 + 1 V → 限幅0～2.4 V → 映射成14-bit DAC码
```

映射近似为：

```text
code = 8339 + voltage × (15955 - 8339) / 2.4
```

NaN/无穷会被替换为安全输出，同时清空IIR状态并增加数值错误计数。超出0～2.4 V会增加限幅计数。

输入2 Vpp的正确接法不是 `-1 V～+1 V`，而是：

```text
2 Vpp，直流偏置+1 V，即实际范围0～2 V
```

### 6.6 性能计数

每个128点块用DWT CYCCNT计时：

```text
480 MHz × 102.4 μs = 49152 cycles
```

若处理周期 `>=49152`，增加 `DeadlineMissCount`。`MaxBlockCycles`记录上电以来最大块处理周期。

此计数已经实现，但还没有得到用户上板后的有效 `mode=1/2` 实测数据。

### 6.7 DMA内存

ADC和SPI缓冲使用：

```c
__attribute__((section("DMA_RAM"), aligned(32)))
```

Keil工程切换到自定义散装文件：

```text
Project/MDK-ARM/Project_stage1.sct
```

已确认链接地址：

```text
FilterRuntimeAdcBuffer  0x24000040，512 bytes
FilterRuntimeSpiWords   0x24000240，1024 bytes
```

即位于DMA可访问的AXI SRAM，不在DMA1无法访问的DTCM。当前工程未启用D-Cache，因此没有额外缓存维护。

## 7. 文本命令和串口

文本命令通过USART1，不是USART2：

```text
USART1 TX = PB14
USART1 RX = PA10
230400 baud, 8N1
```

串口助手需要发送LF；建议统一设置CRLF。解析器忽略CR，在收到LF时才结束并解析一行。命令区分大小写且不能带尾随空格。

新增命令：

```text
EmulateBypass
EmulateIIR
EmulateStop
EmulateStatus
```

返回示例：

```text
EMULATE_STARTED,BYPASS,Fs=1250000
EMULATE_STARTED,IIR,Fs=1250000
EMULATE_STOPPED
EMULATE_ERROR,BYPASS_START_FAILED
EMULATE_ERROR,MODEL_INVALID_OR_START_FAILED
```

状态格式：

```text
EMULATE_STATUS,mode=1,stream=1,blocks=12345,sat=0,numeric=0,dma=0,deadline=0,max_cycles=18000,fit_error=0.012300
```

字段：

| 字段 | 含义 | 正常期望 |
|---|---|---|
| mode | 0停止、1旁路、2 IIR | 运行时1或2 |
| stream | SPI DMA是否已启动 | 1 |
| blocks | 已处理的128点块数 | 持续增加 |
| sat | 输出限幅次数 | 最好0 |
| numeric | NaN/Inf等数值错误 | 必须0 |
| dma | ADC/SPI DMA错误 | 必须0 |
| deadline | 128点处理超时次数 | 必须0 |
| max_cycles | 最大128点处理周期 | 必须小于49152 |
| fit_error | 连续模型拟合相对误差 | 越小越好 |

### 7.1 `EmulateBypass`不会自己产生固定波形

`EmulateBypass`只透传ADC1当前输入：

```text
ADC1输入1 kHz、2 Vpp → 理论输出约1 kHz、2 Vpp
ADC1输入25 kHz、2 Vpp → 理论输出约25 kHz、2 Vpp
ADC1输入50 kHz、2 Vpp → 理论输出约50 kHz、2 Vpp
```

它不会主动设置输入信号源频率，也不会保证输入源当前就是2 Vpp。输入源设置仍由原工程逻辑或外部设备负责。

## 8. 已修复的串口命令丢失问题

用户上板时报告：发送命令有时成功、大多数时候无响应。

根因不是 `strcmp`，而是主循环：

```c
Command_Execute();
Command_Study();
```

原 `Command_Study()` 无论当前是否为 `Study_Button`，函数结尾都会执行：

```c
Command = 0;
```

如果USART1中断在 `Command_Execute()` 已经过了 `EmulateBypass` 判断之后才写入命令，随后 `Command_Study()` 会把它直接清零，导致命令永远等不到下一轮。

提交 `c87df18` 已做最小修复：

```c
void Command_Study(void)
{
    if (Command != Study_Button)
    {
        return;
    }

    /* 原学习流程和打印代码 */
    Command = 0;
}
```

Keil重新构建通过，最新HEX已经生成。但用户尚未反馈重新烧录后命令是否稳定。

如果仍有偶发串口问题，下一步不要继续猜测，应增加：

1. `HAL_UARTEx_ReceiveToIdle_DMA()` 返回值检查。
2. `HAL_UART_ErrorCallback()`，记录ORE/FE/NE错误并恢复接收。
3. 接收行计数、未知命令回显。
4. 最好把ISR中的字符串解析改成事件队列，由主循环消费，避免单个 `volatile Command` 被覆盖。

## 9. FPGA实现

新增RTL：

```text
FPGA_sendwave/rtl/SpiSampleRx.V
FPGA_sendwave/rtl/SpiSampleBridge.V
```

修改顶层：

```text
FPGA_sendwave/rtl/DAC904_WriteTEST.V
```

### 9.1 `SpiSampleRx.V`

- 在SPI SCK域工作。
- Mode 2，在SCK下降沿采样MOSI。
- 组装两个15-bit字。
- 检查7-bit `0x55`标记。
- 检查Word1偶校验。
- 检查8-bit序号连续性。
- 有效样点更新14-bit稳定数据总线并翻转toggle。
- CS上升时重新同步帧边界和序号锁定状态。

### 9.2 `SpiSampleBridge.V`

- 使用toggle同步器把事件送入165 MHz DAC域。
- 14-bit数据总线在SPI域保持整个800 ns采样周期，DAC域在同步toggle到达后捕获。
- 默认看门狗 `330000` 个165 MHz周期，约2 ms。
- 首个有效点后 `stream_active=1`。
- 超时后 `stream_fault=1`，输出8192，直到CS释放。

### 9.3 顶层DAC选择

顶层最终选择：

```text
有效SPI流且未超时 → MCU发送的14-bit最终DAC码
有效SPI流但超时   → 8192安全中点
CS释放/无SPI流     → 原DDS正弦ROM、幅度缩放、偏置和限幅链
```

原UART控制、DDS正弦ROM、幅度控制和学习功能均保留。

### 9.4 QSF/SDC

QSF新增：

```text
mcu_spi_sck  → E6
mcu_spi_mosi → D5
mcu_uart_rx  → A8，同时作为SPI CS_N
```

均使用3.3-V LVTTL。SCK启用弱上拉。

SDC新增：

- 37.5 MHz SPI时钟，周期26.667 ns。
- MOSI输入延迟max 3 ns/min 0 ns。
- SPI域与系统/PLL域异步时钟组。
- 稳定总线+toggle CDC相关false path。
- 共享CS和复位异步控制相关false path。

## 10. 测试和构建结果

### 10.1 ModelSim

测试文件：

```text
FPGA_sendwave/sim/tb_spi_sample_bridge.v
FPGA_sendwave/sim/run_spi_tb.do
```

工具路径：

```text
E:\Modelsim\win64\vsim.exe
```

命令：

```powershell
cd D:\diansai2025\25_diansai_filter_type_detection_base\FPGA_sendwave\sim
E:\Modelsim\win64\vsim.exe -c -do run_spi_tb.do
```

结果：

```text
PASS: SPI sample receiver, checking and CDC bridge
Errors: 0, Warnings: 0
```

覆盖：有效帧、校验错误保持上一点、序号丢失计数并重同步、CDC、超时中点、CS释放和重新同步。

### 10.2 MCU主机参考测试

测试文件：

```text
Project/Tests/test_filter_emulation_reference.py
```

命令：

```powershell
cd D:\diansai2025\25_diansai_filter_type_detection_base\Project\Tests
python -m unittest -v test_filter_emulation_reference.py
```

结果：7/7通过。

覆盖：采样率/半缓冲几何、旁路电压映射、限幅、NaN/Inf、协议标记/序号回卷/偶校验、DF2T冲激响应、稳定正弦、非法模型、半缓冲序号顺序。

注意：这是独立参考测试，不是直接在主机编译HAL生产C。生产C另外由Keil完整构建验证。

### 10.3 Quartus II 13.1

工具路径：

```text
D:\Quartus\quartus\bin64\quartus_sh.exe
```

工程器件：

```text
EP4CE10F17C8
```

结果：

```text
Full compilation successful
Fitter successful
0 errors
Logic elements: 532 / 10320
Memory bits: 229376 / 423936
Pins: 21
```

片上存储仍为一套正弦ROM的229,376 bit，没有增加三角/方波ROM。

SPI时序：

```text
Slow 85C setup  +7.790 ns
Slow 85C hold   +0.485 ns
```

既有165 MHz DDS路径仍有负裕量：

```text
Slow 85C setup  -2.429 ns
Slow 0C setup   -2.028 ns
Fast 0C setup   -0.895 ns
```

还有原PLL/异步复位相关recovery负裕量。这些是基线既有问题，本阶段没有扩大为全工程时序整改。

输出文件：

```text
FPGA_sendwave/prj/DAC904_HighSpeedDAC.sof
FPGA_sendwave/prj/DAC904_HighSpeedDAC.pof
```

### 10.4 Keil μVision

工具：

```text
E:\keil\UV4\UV4.exe
ARMCLANG V6.24
```

构建命令：

```powershell
cd D:\diansai2025\25_diansai_filter_type_detection_base\Project\MDK-ARM
E:\keil\UV4\UV4.exe -b Project.uvprojx -j0 -o codex_build.log
```

在串口竞态修复后的最后一次确认结果：

```text
0 Error(s), 0 Warning(s)
Code=91692
RO-data=89572
RW-data=1600
ZI-data=163056
```

输出文件：

```text
Project/MDK-ARM/Project/Project.hex
Project/MDK-ARM/Project/Project.axf
```

## 11. 当前上板现象

用户已经上板并报告过一次：

```text
EMULATE_STATUS,mode=0,stream=0,blocks=0,sat=0,numeric=0,dma=0,deadline=0,max_cycles=0,fit_error=0.275936
```

解释：

- `mode=0`：实时模式未启动。
- `stream=0`：SPI DMA未启动。
- `blocks=0`：ADC实时处理一次都没执行。
- `max_cycles=0`：没有进入128点处理函数。
- 示波器当时看到的波不能证明旁路成功；很可能是FPGA回退后的原DDS输出，或探头测的是信号源输入端。
- `fit_error=0.275936` 表示连续模型拟合相对误差约27.6%，偏高，但不影响 `EmulateBypass` 是否能启动；可能影响后续IIR等效精度。

随后定位到命令被 `Command_Study()` 抢先清零的竞态，并已在提交 `c87df18` 修复。用户需要重新烧录最新HEX后重测。当前尚未收到修复后的上板结果。

## 12. 建议的下一步上板顺序

### 12.1 烧录和接线

1. FPGA烧录最新 `DAC904_HighSpeedDAC.sof`。
2. MCU烧录最新 `Project.hex`，必须包含提交 `c87df18`。
3. PB10→E6、PB15→D5、PD5→A8，MCU与FPGA共地。
4. USART1接串口助手，230400 8N1，CRLF。
5. 示波器CH1测ADC1实际输入，CH2测DAC904模拟输出，不要两个探头都测在信号源一侧。

### 12.2 先验证命令稳定性

上电先发送多次：

```text
EmulateStatus
```

每次都应在约2～10 ms内返回。正常启动前可看到 `mode=0`。

如果仍然偶发无响应，优先完善UART错误计数和DMA重启返回值，不要先改IIR或FPGA。

### 12.3 验证旁路

发送：

```text
EmulateBypass
```

应立即返回：

```text
EMULATE_STARTED,BYPASS,Fs=1250000
```

等待约1秒后：

```text
EmulateStatus
```

期望：

```text
mode=1
stream=1
blocks持续增加
dma=0
deadline=0
numeric=0
max_cycles非0且<49152
```

如果返回 `BYPASS_START_FAILED`，当前代码还不能说明具体失败阶段。下一步应给 `FilterEmulation_Start()` 增加阶段错误码，区分：

1. SPI2流模式初始化失败。
2. ADC循环DMA重配置失败。
3. `HAL_ADC_Start_DMA`失败。
4. `HAL_TIM_Base_Start`失败。

如果MCU状态显示 `mode=1,stream=1` 但DAC仍无正确波形，用逻辑分析仪依次检查：

```text
A8：流期间应持续低电平
E6：应约37.5 MHz连续时钟
D5：应有15-bit字数据切换
```

### 12.4 旁路频率/幅度验证

信号源设置：

```text
正弦波
2 Vpp
Offset +1 V
实际范围0～2 V
```

分别验证：

```text
1 kHz
25 kHz
50 kHz
```

输出频率应与输入一致，输出幅值理论约2 Vpp，但会受ADC参考、DAC标定、模拟链路和示波器端接影响。

### 12.5 学习和IIR

停止旁路：

```text
EmulateStop
```

学习：

```text
Study_Button
```

学习函数会停止实时流、恢复USART2和原1 MHz双ADC配置。当前 `Command_Study()` 学习后仍会打印最后一个扫频点的大量ADC1/ADC2原始样本，因此串口会输出较多数据。

学习成功后：

```text
EmulateIIR
EmulateStatus
```

如果MCU复位或重新烧录，RAM中的模型会丢失，必须重新学习，否则IIR启动会失败。

### 12.6 连续运行

最终连续运行60秒，要求：

```text
MCU dma=0
MCU deadline=0
MCU numeric=0
FPGA序号/校验错误=0（目前需SignalTap观察）
输出无明显停顿或跳变
```

## 13. 当前未完成和已知风险

1. 尚未完成修复命令竞态后的上板复测。
2. 尚未完成1/25/50 kHz旁路示波器验证。
3. 尚未完成IIR上板输出验证。
4. 尚未获得实际 `max_cycles`，不能只凭Keil编译断言128点一定小于102.4 μs。
5. 尚未完成连续60秒测试。
6. FPGA错误计数没有读回接口，只能用SignalTap或后续增加状态接口。
7. 拟合误差曾测得0.275936，约27.6%，IIR幅频趋势可能可见，但精度可能不理想。
8. 固定204.8 μs延迟未补偿；示波器相位差包含IIR相位和固定流水延迟。
9. 未做ADC测频、锁相、相位预测和自动偏置估计。
10. 固定输入/输出偏置1 V；实际硬件偏置不准会产生直流误差或限幅。
11. FPGA原165 MHz路径有既有负时序裕量。
12. UART接收仍是单个全局枚举事件，没有队列；修复了最主要的无条件清零，但连续快速命令仍可能覆盖。
13. UART DMA重启返回值未检查，也没有UART错误恢复回调。
14. Keil/Quartus输出文件在仓库中被跟踪，构建会产生大量噪声改动；操作前必须保护用户工作树。

## 14. 关键文件索引

### MCU

```text
Project/Core/Src/filter_emulation.c      实时ADC/IIR/打包/SPI DMA/状态
Project/Core/Inc/filter_emulation.h      模式、状态和公共API
Project/Core/Src/spi.c                   SPI2 15-bit/37.5 MHz和TX DMA
Project/Core/Src/main.c                  初始化和ADC/SPI回调
Project/Core/Src/Command.c               文本命令执行和学习入口
Project/Core/Src/usart.c                 USART1行解析、USART2 FPGA旧控制帧
Project/Core/Src/MY_Math.c               连续模型离散化/Jury检查
Project/Core/Inc/My_Math.h               双精度IIR系数结构
Project/Core/Src/dma.c                   DMA1 Stream3中断配置
Project/Core/Src/stm32h7xx_it.c          SPI2 TX DMA IRQ
Project/MDK-ARM/Project.uvprojx          Keil工程
Project/MDK-ARM/Project_stage1.sct       AXI SRAM DMA段
Project/Tests/test_filter_emulation_reference.py
```

### FPGA

```text
FPGA_sendwave/rtl/SpiSampleRx.V
FPGA_sendwave/rtl/SpiSampleBridge.V
FPGA_sendwave/rtl/DAC904_WriteTEST.V
FPGA_sendwave/prj/DAC904_HighSpeedDAC.qsf
FPGA_sendwave/prj/DAC904_HighSpeedDAC.sdc
FPGA_sendwave/sim/tb_spi_sample_bridge.v
FPGA_sendwave/sim/run_spi_tb.do
```

### 输出文件

```text
FPGA_sendwave/prj/DAC904_HighSpeedDAC.sof
FPGA_sendwave/prj/DAC904_HighSpeedDAC.pof
Project/MDK-ARM/Project/Project.hex
Project/MDK-ARM/Project/Project.axf
```

## 15. 给下一个AI的工作原则

1. 先复现用户当前上板现象，再扩大修改范围。
2. 当前第一优先级是确认最新HEX烧录后 `EmulateBypass → mode=1, stream=1`。
3. 如果启动失败，增加明确的阶段错误码；不要一次改动ADC、SPI和IIR多个模块。
4. 如果状态正常但没有输出，先用逻辑分析仪确认A8/E6/D5，再查FPGA。
5. 如果旁路正常而IIR异常，再检查模型有效性、系数、偏置和限幅。
6. 不要把固定204.8 μs延迟误判为IIR相位错误。
7. 不要把 `EmulateBypass` 当作波形发生命令；它只透传ADC输入。
8. 不要清理或覆盖用户当前Keil生成的未提交文件，除非先确认这些改动可丢弃。
9. 未经用户明确要求，不要推送到main/master。
