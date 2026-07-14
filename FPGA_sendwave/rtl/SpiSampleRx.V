module SpiSampleRx(
	input             rstn,
	input             spi_sck,
	input             spi_cs_n,
	input             spi_mosi,
	output reg [13:0] sample_data,
	output reg        sample_toggle,
	output reg        stream_seen,
	output reg [15:0] frame_error_count,
	output reg [15:0] sequence_error_count
	);

	reg [3:0] bit_count;
	reg [14:0] shift_reg;
	reg [14:0] completed_word;

	// STM32 SPI mode 2 changes MOSI on the rising edge and the receiver
	// samples on the falling edge. CS stays low for the complete stream.
	always @(negedge spi_sck or negedge rstn or posedge spi_cs_n) begin
		if (!rstn) begin
			bit_count <= 4'd0;
			shift_reg <= 15'd0;
			sample_data <= 14'd8192;
			sample_toggle <= 1'b0;
			stream_seen <= 1'b0;
			frame_error_count <= 16'd0;
			sequence_error_count <= 16'd0;
			completed_word <= 15'd0;
		end
		else if (spi_cs_n) begin
			bit_count <= 4'd0;
			shift_reg <= 15'd0;
			stream_seen <= 1'b0;
		end
		else begin
			completed_word = {shift_reg[13:0], spi_mosi};
			shift_reg <= completed_word;

			if (bit_count == 4'd14) begin
				bit_count <= 4'd0;
				// One 15-bit transfer is one complete sample:
				// even parity in bit 14 and the 14-bit DAC code below it.
				if ((^completed_word) == 1'b0) begin
					sample_data <= completed_word[13:0];
					sample_toggle <= ~sample_toggle;
					stream_seen <= 1'b1;
				end
				else begin
					frame_error_count <= frame_error_count + 1'b1;
				end
			end
			else begin
				bit_count <= bit_count + 1'b1;
			end
		end
	end

endmodule
