`timescale 1ns/1ps

module tb_spi_sample_bridge;
	reg rstn = 1'b0;
	reg spi_sck = 1'b1;
	reg spi_cs_n = 1'b1;
	reg spi_mosi = 1'b0;
	reg dds_clk = 1'b0;
	wire [13:0] stream_sample;
	wire stream_sample_valid;
	wire stream_active;
	wire stream_fault;
	wire [15:0] frame_errors;
	wire [15:0] sequence_errors;

	always #3 dds_clk = ~dds_clk;

	SpiSampleBridge #(
		.WATCHDOG_CYCLES(1000)
	) dut (
		.rstn(rstn),
		.spi_sck(spi_sck),
		.spi_cs_n(spi_cs_n),
		.spi_mosi(spi_mosi),
		.dds_clk(dds_clk),
		.stream_sample(stream_sample),
		.stream_sample_valid(stream_sample_valid),
		.stream_active(stream_active),
		.stream_fault(stream_fault),
		.frame_error_count(frame_errors),
		.sequence_error_count(sequence_errors)
	);

	task send_word15;
		input [14:0] value;
		integer bit_index;
		begin
			for (bit_index = 14; bit_index >= 0; bit_index = bit_index - 1) begin
				spi_mosi = value[bit_index];
				#10 spi_sck = 1'b0;
				#10 spi_sck = 1'b1;
			end
		end
	endtask

	task send_frame;
		input [13:0] sample;
		input bad_parity;
		reg parity;
		begin
			parity = ^sample;
			send_word15({parity ^ bad_parity, sample});
		end
	endtask

	task require_true;
		input condition;
		input [8*80-1:0] message;
		begin
			if (!condition) begin
				$display("FAIL: %0s", message);
				$finish;
			end
		end
	endtask

	initial begin
		#30 rstn = 1'b1;
		#30 spi_cs_n = 1'b0;
		send_frame(14'h1234, 1'b0);
		#80;
		require_true(stream_active, "first valid frame did not start stream");
		require_true(stream_sample == 14'h1234, "valid sample was not transferred");

		send_frame(14'h2222, 1'b1);
		#80;
		require_true(stream_sample == 14'h1234, "bad parity frame changed output");
		require_true(frame_errors == 16'd1, "bad parity was not counted");

		send_frame(14'h0333, 1'b0);
		#80;
		require_true(stream_sample == 14'h0333, "second valid sample was not accepted");
		require_true(sequence_errors == 16'd0, "unused sequence counter changed");

		#7000;
		require_true(stream_fault, "watchdog did not enter safe state");
		require_true(stream_sample == 14'd8192, "watchdog did not select midpoint");

		spi_cs_n = 1'b1;
		#80;
		require_true(!stream_active && !stream_fault,
		             "CS release did not reset stream session");

		spi_cs_n = 1'b0;
		send_frame(14'h2AAA, 1'b0);
		#80;
		require_true(stream_active && stream_sample == 14'h2AAA,
		             "CS resynchronization failed");

		$display("PASS: SPI sample receiver, checking and CDC bridge");
		$finish;
	end

endmodule
