module StreamLinearInterpolator #(
	parameter [7:0] INTERP_STEPS = 8'd132
	)(
	input              rstn,
	input              clk,
	input              stream_active,
	input              sample_valid,
	input      [13:0]  sample_in,
	output     [13:0]  sample_out
	);

	reg initialized;
	reg [13:0] previous_sample;
	reg signed [27:0] accumulator_q12;
	reg signed [19:0] step_q12;
	reg [7:0] steps_remaining;

	wire signed [14:0] sample_delta;
	wire signed [19:0] sample_delta_extended;
	wire signed [19:0] calculated_step_q12;
	wire signed [27:0] step_q12_extended;
	assign sample_delta = $signed({1'b0, sample_in}) -
	                      $signed({1'b0, previous_sample});
	assign sample_delta_extended = {{5{sample_delta[14]}}, sample_delta};
	// 31 / 4096 differs from 1 / 132 by less than 0.1 percent.  Using
	// (delta << 5) - delta avoids a long multiplier in the 165 MHz domain.
	assign calculated_step_q12 = (sample_delta_extended <<< 5) -
	                             sample_delta_extended;
	assign step_q12_extended = {{8{step_q12[19]}}, step_q12};
	assign sample_out = accumulator_q12[25:12];

	// The MCU delivers one sample every 800 ns.  The DAC clock runs at
	// 165 MHz, exactly 132 nominal DAC clocks per MCU sample.  Delaying the
	// stream by one input sample lets us connect known adjacent samples with
	// a ramp instead of holding each input code for the full 800 ns.
	always @(posedge clk or negedge rstn) begin
		if (!rstn) begin
			initialized <= 1'b0;
			previous_sample <= 14'd8192;
			accumulator_q12 <= 28'sd33554432;
			step_q12 <= 20'sd0;
			steps_remaining <= 8'd0;
		end
		else if (!stream_active) begin
			initialized <= 1'b0;
			previous_sample <= 14'd8192;
			accumulator_q12 <= 28'sd33554432;
			step_q12 <= 20'sd0;
			steps_remaining <= 8'd0;
		end
		else if (sample_valid) begin
			if (!initialized) begin
				initialized <= 1'b1;
				previous_sample <= sample_in;
				accumulator_q12 <= $signed({1'b0, sample_in, 12'd0});
				step_q12 <= 20'sd0;
				steps_remaining <= 8'd0;
			end
			else begin
				accumulator_q12 <= $signed({1'b0, previous_sample, 12'd0});
				step_q12 <= calculated_step_q12;
				steps_remaining <= INTERP_STEPS;
				previous_sample <= sample_in;
			end
		end
		else if (steps_remaining != 8'd0) begin
			accumulator_q12 <= accumulator_q12 + step_q12_extended;
			steps_remaining <= steps_remaining - 1'b1;
		end
	end

endmodule
