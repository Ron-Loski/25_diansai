vlib work
vlog -sv ../rtl/SpiSampleRx.V ../rtl/SpiSampleBridge.V tb_spi_sample_bridge.v
vsim -c work.tb_spi_sample_bridge
run -all
quit -f
