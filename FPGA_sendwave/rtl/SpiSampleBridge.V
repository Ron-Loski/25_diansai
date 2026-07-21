module SpiSampleBridge #(
	parameter integer WATCHDOG_CYCLES = 330000
	)(
	input             rstn,
	input             spi_sck,
	input             spi_cs_n,
	input             spi_mosi,
	input             dds_clk,
	output reg [13:0] stream_sample,
	output reg        stream_sample_valid,
	output reg        stream_active,
	output reg        stream_fault,
	output [15:0]     frame_error_count,
	output [15:0]     sequence_error_count
	);

	wire [13:0] sample_spi;
	wire sample_toggle_spi;
	wire stream_seen_spi;

	SpiSampleRx U_SpiSampleRx(
		.rstn                 ( rstn ),
		.spi_sck              ( spi_sck ),
		.spi_cs_n             ( spi_cs_n ),
		.spi_mosi             ( spi_mosi ),
		.sample_data          ( sample_spi ),
		.sample_toggle        ( sample_toggle_spi ),
		.stream_seen          ( stream_seen_spi ),
		.frame_error_count    ( frame_error_count ),
		.sequence_error_count ( sequence_error_count )
		);

	reg [2:0] toggle_sync;
	reg [2:0] cs_sync;
	// 330000 cycles fits in 19 bits.  Keeping this counter narrow and using
	// equality avoids putting a 32-bit magnitude comparator in the 165 MHz
	// stream_sample safety mux path.
	reg [18:0] watchdog_count;

	always @(posedge dds_clk or negedge rstn) begin
		if (!rstn) begin
			toggle_sync <= 3'd0;
			cs_sync <= 3'b111;
			watchdog_count <= 19'd0;
			stream_sample <= 14'd8192;
			stream_sample_valid <= 1'b0;
			stream_active <= 1'b0;
			stream_fault <= 1'b0;
		end
		else begin
			toggle_sync <= {toggle_sync[1:0], sample_toggle_spi};
			cs_sync <= {cs_sync[1:0], spi_cs_n};
			stream_sample_valid <= 1'b0;

			if (cs_sync[2]) begin
				watchdog_count <= 19'd0;
				stream_active <= 1'b0;
				stream_fault <= 1'b0;
			end
			else if (toggle_sync[2] ^ toggle_sync[1]) begin
				// The source bus remains unchanged for one complete 800ns
				// sample interval, so it is stable before this toggle arrives.
				stream_sample <= sample_spi;
				stream_sample_valid <= 1'b1;
				watchdog_count <= 19'd0;
				stream_active <= 1'b1;
			end
			else if (stream_active && !stream_fault) begin
				if (watchdog_count == WATCHDOG_CYCLES - 1) begin
					stream_fault <= 1'b1;
					stream_sample <= 14'd8192;
				end
				else begin
					watchdog_count <= watchdog_count + 1'b1;
				end
			end
		end
	end

endmodule
