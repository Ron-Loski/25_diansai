# MCU IIR → SPI → FPGA/DAC904（第一阶段）

## 接线

| STM32H7 | FPGA | 用途 |
|---|---|---|
| PB10 / SPI2_SCK | E6 | 37.5 MHz SPI 时钟 |
| PB15 / SPI2_MOSI | D5 | 15-bit 数据 |
| PD5 / USART2_TX 或 GPIO | A8 | 学习阶段 UART TX；实时阶段 SPI CS_N |
| GND | GND | 必须共地 |

AD9833 的 PE15/FSYNC 在实时流期间保持高电平，因此 PB10、PB15 可以共用。SPI 使用 Mode 2、MSB first、15-bit；CS 在整个实时流期间保持低电平。

## 使用顺序

1. 给 FPGA 下载 `FPGA_sendwave/prj/DAC904_HighSpeedDAC.sof`，给 MCU 下载 `Project/MDK-ARM/Project/Project.hex`。
2. 学习阶段保持原接线和命令，执行 `Study_Button`。该命令会先停止实时流、恢复 USART2 和 1 MHz 双 ADC 学习配置。
3. 执行 `EmulateBypass`，先验证输入经 ADC、SPI、FPGA 后能从 DAC904 连续输出。
4. 学习成功后执行 `EmulateIIR`。如果连续模型无效，MCU 返回 `EMULATE_ERROR,MODEL_INVALID_OR_START_FAILED`。
5. 用 `EmulateStatus` 查看运行块数、限幅、数值、DMA、截止期错误和最大 128 点处理周期数。
6. 执行 `EmulateStop`，释放 CS，FPGA 自动恢复原 DDS 输出，MCU 恢复 USART2。

## 协议与时序

- SPI2：75 MHz 内核时钟 / 2 = 37.5 MHz。
- 每点两个 15-bit 字，共 30 clocks，因此数据率为 1.25 MS/s。
- TIM3：240 MHz / 192 = 1.25 MS/s。
- Word0：`7-bit 0x55 + 8-bit sequence`。
- Word1：`1-bit even parity + 14-bit final DAC code`。
- ADC/SPI 均为 256 点循环 DMA，128 点半缓冲；首个完整 ADC 缓冲处理后才启动 SPI，所以固定增加 256 点，即 204.8 μs 延迟。
- FPGA 检查标记、序号和偶校验。坏标记/校验帧保持上一点；序号跳变会计数并从当前帧重新同步。超过约 2 ms 没有新有效帧时输出安全中点，CS 释放后恢复 DDS。

## 第一阶段限制

当前不做测频、锁相、相位预测或固定延迟补偿。示波器上看到的相位差包括 IIR 相位和固定 204.8 μs 流水延迟；这不是本阶段故障判据。固定偏置为 1 V，ADC 按 3.3 V 满量程换算，DAC 输出按 0～2.4 V 映射到约 8339～15955。
