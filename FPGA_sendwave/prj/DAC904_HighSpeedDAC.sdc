
# 50MHz system clock
create_clock -name clk_50m -period 20.000 [get_ports clk]

# Derive PLL output clocks automatically (165MHz / 66MHz)
derive_pll_clocks

# UART input (slow signal, relax constraint)
set_input_delay -clock clk_50m -max 20.0 [get_ports mcu_uart_rx]
set_input_delay -clock clk_50m -min 2.0  [get_ports mcu_uart_rx]

# MCU SPI sample stream: 75MHz / 4 = 18.75MHz. STM32 mode 2 presents
# MOSI before the falling edge.
create_clock -name mcu_spi_sck -period 53.333 [get_ports mcu_spi_sck]
set_input_delay -clock mcu_spi_sck -max 3.0 [get_ports mcu_spi_mosi]
set_input_delay -clock mcu_spi_sck -min 0.0 [get_ports mcu_spi_mosi]

# Reset input
set_input_delay -clock clk_50m -max 10.0 [get_ports rstn]
set_input_delay -clock clk_50m -min 2.0  [get_ports rstn]

# CDC: UART control registers are slow configuration values transferred to the
# 165MHz DDS domain by ctrl_update_toggle. Do not time multi-bit payload paths
# across clock domains; only the toggle synchronizer is timed.
set_false_path -from [get_registers {*phase_step_ctrl* *wave_enable_ctrl* *amp_scale_ctrl*}] -to [get_registers {*phase_step_dds*  *wave_enable_dds*  *amp_scale_dds*}]
# ctrl_update_toggle is the request bit of the same intentional CDC handshake.
# Only its first synchronizer stage is asynchronous; later stages remain timed.
set_false_path -from [get_registers {*ctrl_update_toggle*}] -to [get_registers {*ctrl_update_sync[0]*}]

# Sample payload is held stable in the SPI clock domain and captured only
# after the synchronized toggle reaches the DAC clock domain.
set_clock_groups -asynchronous \
	-group [get_clocks mcu_spi_sck] \
	-group [remove_from_collection [all_clocks] [get_clocks mcu_spi_sck]]

# CS and board reset are deliberately asynchronous controls. The MCU changes
# CS only while SCK is idle; both signals are synchronized before DDS use.
set_false_path -from [get_ports mcu_uart_rx] -to [get_registers {*SpiSampleRx* *SpiSampleBridge*cs_sync*}]
set_false_path -from [get_ports rstn] -to [get_registers {*SpiSampleRx* *SpiSampleBridge*}]
