# STM32H7 未知滤波器学习、IIR 仿真与 SPI 输出优化记录

> 整理日期：2026-07-21
> 工程目录：`H743IIT6/25_diansai_filter_type_detection_base`
> 当前基线分支：`agent/spi-stream-linear-interpolation`
> 基线提交：`34b6907 Add MCU IIR SPI streaming and FPGA interpolation`

## 1. 最终结论

当前工程已经打通以下完整链路：

```text
学习阶段：
信号发生器 ─┬─> MCU ADC1（输入参考）
             └─> 未知模拟滤波器 ─> MCU ADC2（未知滤波器输出）

仿真阶段：
信号发生器 ─> MCU ADC1 ─> 二阶 IIR ─> SPI2 DMA ─> FPGA ─> DAC904
```

最终确认的关键原则如下：

1. 学习时 ADC1 和未知电路必须接到同一个输入节点，传递函数按 `H=ADC2/ADC1` 计算。
2. ADC1、ADC2 都使用 `DC + A·cos(ωt) + B·sin(ωt)` 联合拟合，不再用“固定减 1 V”或“先求普通平均值再去均值”。
3. 连续模型先线性求解得到初值，再用 Levenberg-Marquardt（LM）直接最小化加权复数响应误差。
4. 实时 BYPASS 保持纯整数映射；IIR 使用双精度 Direct Form II Transposed。
5. `filter_emulation.c` 单文件使用 O3，开启 I-Cache，D-Cache 保持关闭。
6. USART1 输出使用异步 DMA，诊断输出不能阻塞 1.25 MS/s 实时采样链路。
7. 最终不保留 `82/103` 交流输出缩放。该系数来自不同负载状态下两次测量值的错误比较，会造成重复衰减。

## 2. 最终工作参数

| 项目 | 当前值 |
|---|---:|
| 实时采样率 | 1.25 MS/s |
| ADC/SPI 缓冲区 | 256 点，双半区 |
| 单次处理块 | 128 点 |
| 单块时间预算 | 102.4 μs |
| 480 MHz CPU 周期预算 | 49152 cycles |
| SPI 数据宽度 | 每点一个 15-bit 字 |
| SPI 有效负载 | bit14 偶校验，bit13:0 DAC 码 |
| 学习扫频 | 1 kHz～200 kHz |
| 扫频步进 | 50 Hz |
| 扫频点数 | 3981 |
| 输出直流中心 | 1 V |
| DAC 有效电压范围 | 0～2.4 V |
| DAC 标定码范围 | 8339～15955 |

## 3. 问题与解决过程

### 3.1 串口只能执行一次命令

#### 现象

第一次发送 `EmulateBypass`、`EmulateStatus` 等命令后，后续命令不再回复；Keil Watch 中有时能看到命令变量变化，但主循环没有继续正确处理。

#### 根因

旧的 `Command_Study()` 每次被主循环调用时都会清空全局 `Command`，即使当前命令不是 `Study_Button`。如果串口中断恰好在 `Command_Execute()` 之后写入新命令，紧接着执行的 `Command_Study()` 会把它清掉。

#### 修复

- `Command_Study()` 在命令不是 `Study_Button` 时立即返回。
- 只有真正消费了学习命令后才清除 `Command`。
- USART1 RX 使用 Receive-to-Idle DMA，并增加行计数、错误计数、ORE、重启失败等诊断。
- 学习开始前先消费 `Study_Button`，学习过程中收到的 `EmulateStatus` 不再被无条件清除。

### 3.2 启动文件汇编失败

#### 现象

```text
startup_stm32h743xx.s, Error A1163E: Unknown opcode R0
LDR R0, =ExitRun0Mode
```

#### 原因与处理

启动文件对应位置的排版/指令字段被破坏，ARM 汇编器把寄存器误识别成操作码。恢复标准汇编格式后重新生成对象文件。后续 LM 使用较大的局部矩阵，又将启动栈从 `0x400` 增加到 `0x2000`（8 KiB），避免学习完成阶段发生栈溢出。

### 3.3 初版实时链路严重超时

初版 BYPASS 状态曾出现：

```text
pending=3
pending_overrun=25318
deadline=8858
max_cycles=200528
```

128 点只有 49152 cycles 的预算，`max_cycles=200528` 表明处理耗时超过预算约 4 倍。其主要问题包括：

- BYPASS 每点进行 `double` 电压换算。
- 每点协议处理和校验存在不必要循环。
- 实时处理文件处于较低优化等级。
- ADC/SPI DMA 半区所有权和处理时机不够清晰。
- 串口打印可能占用实时路径。

#### 优化措施

1. BYPASS 改成 ADC 码到 DAC 码的纯整数映射。
2. 校验改成固定次数异或折叠，不做数据相关循环。
3. 每个采样点只发送一个 15-bit 字，降低传输和打包开销。
4. ADC 回调只设置半区 pending 位，实际处理放到服务函数中完成。
5. 引入 ADC pending mask 与 SPI free mask，只有 DMA 已释放的半区才允许重写。
6. 使用 DWT `CYCCNT` 记录最大块周期和 deadline miss。
7. `filter_emulation.c` 单文件 O3，并用 `FILTER_EMULATION_O3` 编译宏保护；若 Keil 未加载单文件配置则主动编译失败，避免静默生成慢版本。

#### 中间结果

BYPASS 优化后曾达到：

```text
deadline=0
max_cycles=11639
```

后续稳定测试达到：

```text
pending_overrun=0
deadline=0
max_cycles=26455
```

### 3.4 I-Cache、D-Cache 和串口 DMA

#### I-Cache

开启 `SCB_EnableICache()`，减少从 Flash 取指的等待。I-Cache 只缓存指令，不涉及 ADC/SPI DMA 数据一致性，适合当前实时运算路径。

#### D-Cache

D-Cache 当前保持关闭。原因是 ADC/SPI DMA 缓冲区由 DMA 和 CPU 共同访问；若直接开启 D-Cache，必须对缓存行执行 clean/invalidate，或把 DMA 缓冲区放入不可缓存区域。当前关闭 D-Cache 不影响功能，只放弃一部分数据访问加速，换取更简单可靠的 DMA 一致性。

#### USART1 TX DMA

早期同步/等待式串口发送会占用实时处理时间，状态中出现过很大的 `uart_tx_wait`。改成环形队列加 USART1 TX DMA 后：

- 实时链路不等待串口发送完成。
- 队列满时丢弃诊断字节，并通过 `uart_tx_drop` 暴露。
- DMA 错误通过 `uart_tx_err` 暴露。
- 多行浮点拟合诊断只在实时流停止且学习结束后输出。

### 3.5 IIR 实时性能不足

#### 现象

早期 IIR 状态曾出现：

```text
pending_overrun=50421
deadline=44793
max_cycles=112525
```

#### 优化

- IIR 使用局部状态变量，减少结构体和内存反复访问。
- 使用 Direct Form II Transposed：

```text
y  = B0*x + S1
S1 = B1*x - A1*y + S2
S2 = B2*x - A2*y
```

- 系数和状态保留双精度，避免高采样率下极点靠近单位圆时精度不足。
- 单文件 O3 和 I-Cache 加速核心循环。
- 将实时运算与 DMA 中断解耦，并严格检查 SPI 半区所有权。

#### 达标结果

```text
pending_overrun=0
deadline=0
max_cycles=38648
```

`38648 < 49152`，满足 1.25 MS/s 的实时预算。

### 3.6 高频波形异常与 SPI 排查

#### 现象

BYPASS 在 1～10 kHz 看起来正常，超过 10 kHz 后出现台阶、竖向尖峰和高频毛刺；50 kHz 尤其明显。MCU 状态却显示：

```text
pending_overrun=0
deadline=0
spi_underrun=0
```

#### 排查方法

增加两个不依赖 ADC 和 IIR 的测试命令：

- `EmulateSpiTestDC`：持续发送 1 V 对应的固定 DAC 码。
- `EmulateSpiTest50k`：使用 25 点查表，在 1.25 MS/s 下生成精确 50 kHz 正弦。

典型性能：

```text
SPI_TEST_DC:  max_cycles≈398
SPI_TEST_50K: max_cycles≈3127
```

这两个测试把问题范围锁定在 MCU SPI 物理发送、帧协议、FPGA SPI 接收和 DAC 输出链路，而不是 ADC 或 IIR。

#### 最终根因

板上曾烧录了错误/旧的 FPGA 工程，导致 MCU 发送协议与 FPGA 接收逻辑不匹配。换成正确 FPGA bitstream 后 SPI 路线恢复正常。这个案例说明：MCU 的 `deadline=0` 只能证明 MCU 来得及生成数据，不能证明 FPGA 当前加载了匹配的接收协议。

### 3.7 学习误差很大

#### 初始结果

```text
fit_error=0.636900
fit_mag_error=0.375417
fit_phase_error=18.038979°
fit_passband_error=0.732998
fit_stopband_error=0.038663
fit_valid_points=3981
```

全部 3981 点有效，说明 ADC 扫频没有卡死；主要问题是通带复数响应拟合误差，而不是阻带噪声。

#### 问题一：固定减 1 V

ADC1 原先直接减理论 1 V 偏置。实际信号偏置和 ADC 标定存在误差，会把直流误差混入正弦检测。

#### 问题二：普通平均值去直流

一度改成每个扫频点对 1000 点采样求平均值，再分别去均值，但效果仍有限：

```text
fit_error=0.625381
fit_passband_error=0.719589
```

原因是 1000 点窗口不是所有 50 Hz 步进频率的整数周期。普通平均值中会包含一部分正弦分量；ADC1 和 ADC2 相位又不同，因此误差无法在 `ADC2/ADC1` 中完全抵消。

#### 正确方法：联合拟合直流和正弦

每一路分别拟合：

```text
x[n] = DC + A·cos(ωn) + B·sin(ωn)
```

用 3×3 正规方程同时求出 DC、余弦系数和正弦系数。复数相量按：

```text
X = A - jB
H(jω) = Y(jω) / X(jω)
```

这样即使窗口包含 1.25、1.30 等非整数周期，也不会把正弦分量误当成直流删除。

### 3.8 拟合算法有偏差

联合正弦检测改善了测量，但原来的连续模型线性最小二乘仍不能准确贴合带通响应。早期 10 kHz 实测与拟合对比为：

```text
meas_mag=0.556809, meas_phase=43.881383°
fit_mag =0.346890, fit_phase =71.729513°
```

判型为 BANDPASS 是正确的，但线性方程在最终复数响应误差意义下并非最优。

#### LM 非线性优化

最终方案：

1. 保留线性最小二乘，只用于生成稳定初值。
2. 按滤波器类型选择有效系数。
3. 使用 LM 迭代直接最小化所有有效点的加权复数残差。
4. 对输出低于 ADC 噪声门限的深阻带点平滑降权，但最低仍保留 2% 权重。
5. 第一版不增加额外纯延迟 `exp(-jωτ)`，避免模型复杂度过早增加。
6. LM 限制为 12 次迭代、每次最多 6 次阻尼尝试，并设置 3 s 时间预算。

#### 最终拟合结果

```text
FILTER_STUDY_DONE,type=3,model_valid=1,lm_budget_hit=0,fit_error=0.018689

fit_type=3              (BANDPASS)
fit_error=0.018689
fit_mag_error=0.008763
fit_phase_error=2.815707°
fit_passband_error=0.004642
fit_stopband_error=0.001920
fit_valid_points=3981
```

拟合误差由约 62% 降到 1.87%，通带误差由约 72% 降到 0.46%。

典型锚点：

| 频率 | 实测幅值 | 拟合幅值 | 实测相位 | 拟合相位 |
|---:|---:|---:|---:|---:|
| 1 kHz | 0.050318 | 0.052418 | 85.0529° | 86.1656° |
| 5 kHz | 0.264509 | 0.268357 | 69.5153° | 69.9792° |
| 10 kHz | 0.551746 | 0.554893 | 44.7087° | 44.9344° |
| 20 kHz | 0.759191 | 0.760421 | -14.1366° | -14.0411° |
| 50 kHz | 0.331009 | 0.324712 | -66.7903° | -65.5274° |
| 100 kHz | 0.162642 | 0.158498 | -83.1396° | -78.3340° |
| 150 kHz | 0.109490 | 0.105114 | -89.5673° | -82.2933° |
| 200 kHz | 0.082046 | 0.078688 | -94.2764° | -84.2385° |

### 3.9 学习到 200 kHz 后看似卡死

#### 现象

示波器停在 200 kHz，串口没有完成提示，`EmulateStatus` 也不能及时返回。

#### 原因

扫频已经完成，但随后还要计算 3981 个复数传递点并进行 LM；早期版本没有阶段提示、时间预算和学习期间状态服务，因此外观看起来像卡死。LM 较大的局部矩阵也暴露了默认栈过小的问题。

#### 修复

- 增加 `FILTER_STUDY_STARTED`、`FILTER_STUDY_DONE` 和 `FILTER_STUDY_FAILED`。
- 增加 `study_active/study_stage/study_index/study_freq`。
- 增加 `adc1_pending/adc2_pending`、ADC 超时和失败频率。
- LM 循环中周期性服务状态请求，并设置时间预算及 `lm_budget_hit`。
- 栈扩大到 8 KiB。
- 删除学习结束时无意义的 1000 行原始 ADC 打印。

最终学习一次约 44 s，并能正常结束：

```text
study_active=0
study_stage=6
study_index=3980
study_freq=200000
study_adc_timeouts=0
lm_budget_hit=0
```

### 3.10 输出幅度比较与错误的 `82/103` 校准

#### 最初的错误判断

曾比较以下两组并推导出：

```text
未知电路输入 1.64 Vpp，输出 0.920 Vpp
MCU 单独接信号源时，BYPASS 输入/输出观察值约 2.06 Vpp
K = 1.64 / 2.06 = 82 / 103 ≈ 0.7961
```

随后把该系数同时加到 BYPASS 和 IIR 的交流输出上。这个比较不成立，因为两次测量的负载拓扑不同：信号发生器同时驱动 ADC 和未知电路时，实际输入降到 1.64 Vpp；只驱动 ADC 时变成 2.06 Vpp。

#### 同一接线状态下的验证

```text
信号源同时接 ADC 和未知电路：
输入              1.64 Vpp
未知电路输出      0.912 Vpp
带0.796缩放的模拟输出 0.700 Vpp

信号源只接 ADC：
输入              2.06 Vpp
带0.796缩放的模拟输出 0.904 Vpp
```

归一化增益：

```text
未知电路：0.912 / 1.64 = 0.556
错误校准后的模拟：0.700 / 1.64 = 0.427
```

模拟结果低的原因正是额外乘了一次 0.796。去掉它后，0.700 Vpp 理论恢复到：

```text
0.700 / 0.7961 ≈ 0.879 Vpp
```

与实际 0.912 Vpp 的差约 3.6%。

#### 最终处理

- 删除 BYPASS 中 `82/103` 的 Q15 交流缩放。
- 删除 IIR 输出中的 `82/103` 浮点交流缩放。
- BYPASS 恢复 ADC 电压到 DAC 电压的直接整数映射。
- IIR 恢复 `outputVoltage = outputAc + 1 V`。
- 后续任何幅度校准都必须在完全相同的接线、负载、探头和示波器设置下，同时测量输入与输出。

## 4. 当前状态诊断字段

`EmulateStatus` 的关键字段：

| 字段 | 含义 | 正常目标 |
|---|---|---|
| `mode` | 0停止、1 BYPASS、2 IIR、3 50k测试、4 DC测试 | 与命令一致 |
| `stream` | SPI DMA 是否运行 | 运行时为1 |
| `pending` | 待处理ADC半区掩码 | 通常0，偶发瞬时1可接受 |
| `spi_free` | SPI DMA已释放半区掩码 | 动态变化 |
| `blocks` | 已处理128点块数 | 持续增加 |
| `pending_overrun` | ADC处理积压/次序重同步 | 应为0 |
| `sat` | ADC/DAC限幅计数 | 应接近0 |
| `numeric` | NaN/Inf等数值错误 | 必须0 |
| `dma` | ADC/SPI DMA错误 | 必须0 |
| `deadline` | 块处理超过49152周期 | 必须0 |
| `max_cycles` | 最大128点处理周期 | 必须小于49152 |
| `fit_error` | 加权复数综合误差 | 越小越好 |
| `fit_mag_error` | 幅值相对RMS误差 | 越小越好 |
| `fit_phase_error` | 有效点相位RMS误差，单位度 | 越小越好 |
| `fit_passband_error` | -3 dB通带复数误差 | 越小越好 |
| `fit_stopband_error` | -20 dB阻带残差 | 越小越好 |
| `fit_valid_points` | 有效扫频点数 | 当前应为3981 |
| `study_stage` | 学习阶段 | 完成为6 |
| `study_adc_timeouts` | 学习ADC超时次数 | 应为0 |
| `lm_budget_hit` | LM是否达到3 s预算 | 正常为0 |
| `uart_tx_err` | USART1 TX DMA错误 | 应为0 |
| `uart_tx_drop` | 诊断队列满时丢弃字节数 | 最好为0 |

## 5. 推荐测试流程

### 5.1 学习

1. 信号发生器同时连接 MCU ADC1 和未知滤波器输入。
2. 未知滤波器输出连接 MCU ADC2。
3. 确认两个输入节点是真正同一点，并共地。
4. 发送 `Study_Button`。
5. 等待 `FILTER_STUDY_DONE`。
6. 发送 `EmulateStatus`，确认：

```text
fit_valid_points=3981
study_active=0
study_stage=6
study_adc_timeouts=0
lm_budget_hit=0
```

### 5.2 SPI/DAC 基础链路

```text
EmulateSpiTestDC
EmulateStop
EmulateSpiTest50k
EmulateStop
```

DC 应接近 1 V；50 kHz 应无大面积竖向尖峰、随机台阶和协议失步。

### 5.3 BYPASS

保持与未知电路比较时完全相同的负载拓扑，发送：

```text
EmulateBypass
EmulateStatus
```

输入为 1.64 Vpp 时，BYPASS 理想输出也应约为 1.64 Vpp。重点确认：

```text
pending_overrun=0
deadline=0
max_cycles<49152
```

### 5.4 IIR 对比

发送：

```text
EmulateStop
EmulateIIR
EmulateStatus
```

同时记录：

- 未知滤波器实际输入 Vpp。
- 未知滤波器实际输出 Vpp。
- MCU/FPGA/DAC 模拟输出 Vpp。
- 三者的频率、偏置和相位。

比较时优先使用归一化增益：

```text
实际增益 = 未知输出Vpp / 未知输入Vpp
模拟增益 = 模拟输出Vpp / MCU ADC输入Vpp
```

不要比较不同负载状态下的绝对 Vpp。

## 6. 当前构建与验证

撤销错误交流校准后的最终构建结果：

```text
ARMCLANG 6.24
0 Error(s), 0 Warning(s)
Program Size: Code=103034 RO-data=90878 RW-data=9280 ZI-data=170440
```

主机参考测试：

```text
13 tests passed
```

当前固件：

```text
Project/MDK-ARM/Project/Project.hex
SHA256: E89A7C80E6A652AADFEE92BA85A0717290895BE2CF834CFB3E2F732A71C4F86C
```

## 7. 关键源码位置

| 文件 | 作用 |
|---|---|
| `Project/Core/Src/MY_Math.c` | 扫频、ADC同步检测、联合DC/正弦拟合、复数传递函数、线性初值、LM、误差指标、离散化 |
| `Project/Core/Inc/My_Math.h` | 模型、拟合指标及学习状态定义 |
| `Project/Core/Src/filter_emulation.c` | BYPASS/IIR实时块处理、SPI测试、帧打包、DMA半区调度、性能计数、状态输出 |
| `Project/Core/Inc/filter_emulation.h` | 仿真模式和运行状态定义 |
| `Project/Core/Src/Command.c` | 串口命令解析、学习开始/完成/失败回复 |
| `Project/Core/Src/usart.c` | USART1 Receive-to-Idle DMA、异步TX DMA及错误计数 |
| `Project/Core/Src/spi.c` | SPI2命令模式/15-bit流模式切换 |
| `Project/Core/Src/main.c` | I-Cache开启、主循环服务和HAL回调接入 |
| `Project/MDK-ARM/Project.uvprojx` | `filter_emulation.c` 单文件O3配置 |
| `Project/MDK-ARM/startup_stm32h743xx.s` | 8 KiB启动栈 |
| `Project/Tests/test_filter_emulation_reference.py` | BYPASS映射、协议、IIR、联合拟合、噪声权重、LM等参考测试 |

## 8. 当前仍需注意的事项

1. 正确 MCU 固件必须配套正确 FPGA bitstream；烧错 FPGA 工程会表现为高频毛刺或完全无效。
2. D-Cache 尚未开启；如果后续开启，必须先设计 DMA 缓冲区缓存一致性方案。
3. FPGA 物理输出与未知电路的绝对幅度比较必须采用相同负载状态。
4. 高阻输入设置、探头倍率、示波器端接和信号源 `High-Z/50 Ω` 设置都会改变实际 Vpp。
5. `fit_error` 很小只说明连续二阶模型拟合测量数据良好；最终模拟误差还包含ADC/DAC标定、离散化、固定流水延迟和模拟输出级误差。
6. 当前未在模型中加入纯延迟项。若低中频幅值吻合、但高频相位呈近似线性增加的误差，再考虑拟合 `exp(-jωτ)`。
7. 当前源码修改和大量 Keil/Quartus 构建产物仍位于工作树中；提交 Git 时应只选择确认过的源码、工程配置、测试和本文档，避免把无关的临时数据库整体提交。

## 9. 方法论总结

这次调试中最重要的经验有三点：

1. **先归一化再比较。** 输入幅度因负载变化时，直接比较两个输出Vpp会得到错误校准系数。
2. **用隔离测试缩小范围。** DC和50 kHz SPI测试绕过ADC/IIR，能快速区分算法问题与SPI/FPGA问题。
3. **状态正常不等于整条链路正常。** `deadline=0` 只证明MCU实时预算达标；还必须验证FPGA bitstream、协议、物理接线和DAC模拟输出。
