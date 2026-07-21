module DAC904_WriteTEST(
	input clk,
	input rstn,
	input mcu_uart_rx,
	input mcu_spi_sck,
	input mcu_spi_mosi,

	output clk_driver,
	output [13:0]IO_data,
	output dac_gnd
	);

	wire areset, pll165m_lockedPIN, pll_65M, pll_165M;
	assign areset = ~rstn;

	pll165m	U0_pll165m_inst (
		.areset ( areset ),
		.inclk0 ( clk ),
		.c0 ( pll_65M ),
		.c1 ( pll_165M ),
		.locked ( pll165m_lockedPIN )
		);

	// DDS frequency control words, Fs = 165MHz, 32-bit phase accumulator.
	// PhaseStep = f_out / 165000000 * 2^32.
	parameter freCtrlWord_1k   = 32'd26030;
	parameter freCtrlWord_2k   = 32'd52060;
	parameter freCtrlWord_2k5  = 32'd65075;
	parameter freCtrlWord_100k = 32'd2603010;
	parameter freCtrlWord_1M   = 32'd26030104;
	parameter freCtrlWord_10M  = 32'd260301048;
	parameter freCtrlWord_20M  = 32'd520602096;
	parameter freCtrlWord_30M  = 32'd780903144;
	parameter freCtrlWord_40M  = 32'd1041204192;
	parameter freCtrlWord_50M  = 32'd1301505241;

	wire [7:0] uart_rx_data;
	wire uart_rx_done;

	UartRx #(
		.CLKS_PER_BIT ( 16'd217 )
	) U4_UartRx (
		.clk      ( clk ),
		.rstn     ( rstn ),
		.uart_rx  ( mcu_uart_rx ),
		.rx_data  ( uart_rx_data ),
		.rx_done  ( uart_rx_done )
	);

	reg [2:0] uart_frame_index;
	reg [7:0] uart_cmd;
	reg [31:0] uart_data;
	reg [7:0] uart_xor;

	reg [31:0] phase_step_ctrl;
	reg wave_enable_ctrl;
	reg [10:0] amp_scale_ctrl;
	reg ctrl_update_toggle;

	// Calibrated from the scope: scale 209 measured about 1.05Vpp.
	// Scope-calibrated default: scale 204 gives about 1.00Vpp. The
	// 147-code guard keeps the measured minimum near +20mV.
	localparam [10:0] AMP_SCALE_MAX = 11'd476;
	localparam [10:0] AMP_SCALE_DEFAULT = 11'd204;
	localparam signed [17:0] UNIPOLAR_GUARD_CODE = 18'sd147;

	// UART amplitude command remains normalized to 0..1024.
	// Full command scale is calibrated to a maximum near 0V..2.40V.
	wire [20:0] amp_scale_product;
	wire [20:0] amp_scale_rounded;
	wire [10:0] amp_scale_mapped;
	assign amp_scale_product = uart_data[10:0] * AMP_SCALE_MAX;
	assign amp_scale_rounded = amp_scale_product + 21'd512;
	assign amp_scale_mapped = amp_scale_rounded[20:10];

	always @(posedge clk or negedge rstn) begin
		if (!rstn) begin
			uart_frame_index <= 3'd0;
			uart_cmd <= 8'd0;
			uart_data <= 32'd0;
			uart_xor <= 8'd0;
			phase_step_ctrl <= freCtrlWord_100k;
			wave_enable_ctrl <= 1'b1;
			amp_scale_ctrl <= AMP_SCALE_DEFAULT;
			ctrl_update_toggle <= 1'b0;
		end
		else if (uart_rx_done) begin
			case (uart_frame_index)
				3'd0: begin
					if (uart_rx_data == 8'hA5) begin
						uart_frame_index <= 3'd1;
						uart_xor <= 8'hA5;
					end
				end

				3'd1: begin
					uart_cmd <= uart_rx_data;
					uart_xor <= uart_xor ^ uart_rx_data;
					uart_frame_index <= 3'd2;
				end

				3'd2: begin
					uart_data[7:0] <= uart_rx_data;
					uart_xor <= uart_xor ^ uart_rx_data;
					uart_frame_index <= 3'd3;
				end

				3'd3: begin
					uart_data[15:8] <= uart_rx_data;
					uart_xor <= uart_xor ^ uart_rx_data;
					uart_frame_index <= 3'd4;
				end

				3'd4: begin
					uart_data[23:16] <= uart_rx_data;
					uart_xor <= uart_xor ^ uart_rx_data;
					uart_frame_index <= 3'd5;
				end

				3'd5: begin
					uart_data[31:24] <= uart_rx_data;
					uart_xor <= uart_xor ^ uart_rx_data;
					uart_frame_index <= 3'd6;
				end

				3'd6: begin
					if (uart_rx_data == uart_xor) begin
						if (uart_cmd == 8'h01) begin
							phase_step_ctrl <= uart_data;
							ctrl_update_toggle <= ~ctrl_update_toggle;
						end
						else if (uart_cmd == 8'h02) begin
							wave_enable_ctrl <= uart_data[0];
							ctrl_update_toggle <= ~ctrl_update_toggle;
						end
						else if (uart_cmd == 8'h03) begin
							if (uart_data > 32'd1024)
								amp_scale_ctrl <= AMP_SCALE_MAX;
							else
								amp_scale_ctrl <= amp_scale_mapped;
							ctrl_update_toggle <= ~ctrl_update_toggle;
						end
					end
					uart_frame_index <= 3'd0;
				end

				default: begin
					uart_frame_index <= 3'd0;
				end
			endcase
		end
	end

	reg [2:0] ctrl_update_sync;
	reg [31:0] phase_step_dds;
	reg wave_enable_dds;
	reg [10:0] amp_scale_dds;
	reg signed [17:0] unipolar_bias_dds;

	always @(posedge pll_165M or negedge rstn) begin
		if (!rstn) begin
			ctrl_update_sync <= 3'd0;
			phase_step_dds <= freCtrlWord_100k;
			wave_enable_dds <= 1'b1;
			amp_scale_dds <= AMP_SCALE_DEFAULT;
			unipolar_bias_dds <= 18'sd8192
				+ 18'sd1632
				+ UNIPOLAR_GUARD_CODE;
		end
		else begin
			ctrl_update_sync <= {ctrl_update_sync[1:0], ctrl_update_toggle};
			// Precompute the DC bias in the DDS clock domain. It follows an
			// amplitude update by one clock and stays out of the sample datapath.
			if (amp_scale_dds == 11'd0)
				unipolar_bias_dds <= 18'sd8192;
			else
				unipolar_bias_dds <= 18'sd8192
					+ $signed({4'd0, amp_scale_dds, 3'b000})
					+ UNIPOLAR_GUARD_CODE;
			if (ctrl_update_sync[2] ^ ctrl_update_sync[1]) begin
				phase_step_dds <= phase_step_ctrl;
				wave_enable_dds <= wave_enable_ctrl;
				amp_scale_dds <= amp_scale_ctrl;
			end
		end
	end

	wire [13:0] romAddr;
	wire [13:0] dacData;

	PhaseAccumulator U1_PhaseAccumulator(
	   .CLK      ( pll_165M ),
	   .RSTn     ( rstn ),
	   .PhaseStep( phase_step_dds ),
	   .MemAddr  ( romAddr )
	);

	rom_14B_Sin	U2_rom_14B_Sin(
		.address ( romAddr ),
		.clock   ( pll_165M ),
		.q       ( dacData )
		);

	assign clk_driver = pll_165M;
	assign dac_gnd = 1'b0;

	wire [13:0] dacOutputData;
	reg signed [14:0] dac_centered_reg;
	reg signed [26:0] dac_mult_reg;
	reg signed [16:0] dac_scaled_reg;
	reg signed [17:0] dac_offset_reg;
	reg [13:0] dacAmpData;

	always @(posedge pll_165M or negedge rstn) begin
		if (!rstn) begin
			dac_centered_reg <= 15'sd0;
			dac_mult_reg <= 27'sd0;
			dac_scaled_reg <= 17'sd0;
			dac_offset_reg <= 18'sd8192;
			dacAmpData <= 14'd8192;
		end
		else begin
			dac_centered_reg <= $signed({1'b0, dacData}) - 15'sd8192;
			dac_mult_reg <= dac_centered_reg * $signed({1'b0, amp_scale_dds});
			dac_scaled_reg <= dac_mult_reg[26:10];
			dac_offset_reg <= $signed({dac_scaled_reg[16], dac_scaled_reg})
				+ unipolar_bias_dds;

			if (dac_offset_reg > 18'sd16383)
				dacAmpData <= 14'd16383;
			else if (dac_offset_reg < 18'sd0)
				dacAmpData <= 14'd0;
			else
				dacAmpData <= dac_offset_reg[13:0];
		end
	end

	wire [13:0] stream_sample_dds;
	wire stream_sample_valid_dds;
	wire [13:0] stream_sample_interpolated;
	wire stream_active_dds;
	wire stream_fault_dds;
	wire [15:0] spi_frame_error_count;
	wire [15:0] spi_sequence_error_count;

	// A8 is shared by the legacy UART receiver and SPI CS. UART traffic is
	// present only while SCK is idle; real-time streaming holds A8 low.
	SpiSampleBridge U4_SpiSampleBridge(
		.rstn                 ( rstn ),
		.spi_sck              ( mcu_spi_sck ),
		.spi_cs_n             ( mcu_uart_rx ),
		.spi_mosi             ( mcu_spi_mosi ),
		.dds_clk              ( pll_165M ),
		.stream_sample        ( stream_sample_dds ),
		.stream_sample_valid  ( stream_sample_valid_dds ),
		.stream_active        ( stream_active_dds ),
		.stream_fault         ( stream_fault_dds ),
		.frame_error_count    ( spi_frame_error_count ),
		.sequence_error_count ( spi_sequence_error_count )
		);

	StreamLinearInterpolator U5_StreamLinearInterpolator(
		.rstn        ( rstn ),
		.clk         ( pll_165M ),
		.stream_active( stream_active_dds ),
		.sample_valid( stream_sample_valid_dds ),
		.sample_in   ( stream_sample_dds ),
		.sample_out  ( stream_sample_interpolated )
		);

	assign dacOutputData = stream_active_dds ?
		(stream_fault_dds ? 14'd8192 : stream_sample_interpolated) :
		(wave_enable_dds ? dacAmpData : 14'd8192);

	DAC904_WriteModule U3_DAC904_WriteModule(
		 .DAC_CLKneg( pll_165M ),
		 .RSTn      ( rstn ),
		 .inputdata ( dacOutputData ),
		 .outputData( IO_data )
	);

	endmodule
