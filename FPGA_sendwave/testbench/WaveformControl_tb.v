`timescale 1ns/1ps

module WaveformControl_tb;
	reg clk;
	reg rstn;
	reg [13:0] phase_addr;
	reg [13:0] sine_data;
	reg [1:0] wave_type;
	reg [13:0] rect_rise_addr;
	wire [13:0] wave_data;

	reg [7:0] command;
	reg [31:0] command_data;
	reg [1:0] current_wave_type;
	reg [13:0] current_rect_rise_addr;
	wire command_accepted;
	wire [1:0] next_wave_type;
	wire [13:0] next_rect_rise_addr;

	integer errors;

	WaveformGenerator dut_generator(
		.clk            ( clk ),
		.rstn           ( rstn ),
		.phase_addr     ( phase_addr ),
		.sine_data      ( sine_data ),
		.wave_type      ( wave_type ),
		.rect_rise_addr ( rect_rise_addr ),
		.wave_data      ( wave_data )
		);

	WaveformCommandDecoder dut_decoder(
		.command                ( command ),
		.data                   ( command_data ),
		.current_wave_type      ( current_wave_type ),
		.current_rect_rise_addr ( current_rect_rise_addr ),
		.command_accepted       ( command_accepted ),
		.next_wave_type         ( next_wave_type ),
		.next_rect_rise_addr    ( next_rect_rise_addr )
		);

	always #5 clk = ~clk;

	task check_sample;
		input [1:0] test_wave_type;
		input [13:0] test_phase_addr;
		input [13:0] test_sine_data;
		input [13:0] test_rect_rise_addr;
		input [13:0] expected_data;
		begin
			@(negedge clk);
			wave_type = test_wave_type;
			phase_addr = test_phase_addr;
			sine_data = test_sine_data;
			rect_rise_addr = test_rect_rise_addr;
			@(posedge clk);
			@(posedge clk);
			#1;
			if (wave_data !== expected_data) begin
				$display("SAMPLE ERROR: wave=%0d addr=%0d got=%0d expected=%0d",
					test_wave_type, test_phase_addr, wave_data, expected_data);
				errors = errors + 1;
			end
		end
	endtask

	task check_decode;
		input [7:0] test_command;
		input [31:0] test_data;
		input expected_accepted;
		input [1:0] expected_wave_type;
		input [13:0] expected_rect_rise_addr;
		begin
			command = test_command;
			command_data = test_data;
			#1;
			if ((command_accepted !== expected_accepted) ||
				(next_wave_type !== expected_wave_type) ||
				(next_rect_rise_addr !== expected_rect_rise_addr)) begin
				$display("DECODE ERROR: cmd=%h data=%0d accepted=%b wave=%0d rise=%0d",
					test_command, test_data, command_accepted,
					next_wave_type, next_rect_rise_addr);
				errors = errors + 1;
			end
		end
	endtask

	initial begin
		clk = 1'b0;
		rstn = 1'b0;
		phase_addr = 14'd0;
		sine_data = 14'd8192;
		wave_type = 2'd0;
		rect_rise_addr = 14'd8192;
		command = 8'd0;
		command_data = 32'd0;
		current_wave_type = 2'd1;
		current_rect_rise_addr = 14'd12288;
		errors = 0;

		repeat (2) @(posedge clk);
		#1 rstn = 1'b1;

		// Sine passthrough and invalid generator type fallback.
		check_sample(2'd0, 14'd1234, 14'd5678, 14'd8192, 14'd5678);
		check_sample(2'd3, 14'd4321, 14'd8765, 14'd8192, 14'd8765);

		// Triangle landmarks from ROM_14B_TRIANG.mif.
		check_sample(2'd1, 14'd0,     14'd0, 14'd8192, 14'd0);
		check_sample(2'd1, 14'd4095,  14'd0, 14'd8192, 14'd8190);
		check_sample(2'd1, 14'd4096,  14'd0, 14'd8192, 14'd8192);
		check_sample(2'd1, 14'd8191,  14'd0, 14'd8192, 14'd16382);
		check_sample(2'd1, 14'd8192,  14'd0, 14'd8192, 14'd16382);
		check_sample(2'd1, 14'd12287, 14'd0, 14'd8192, 14'd8192);
		check_sample(2'd1, 14'd12288, 14'd0, 14'd8192, 14'd8190);
		check_sample(2'd1, 14'd16383, 14'd0, 14'd8192, 14'd0);

		// Low/high transition for every supported rectangle duty setting.
		check_sample(2'd2, 14'd14745, 14'd0, 14'd14746, 14'd0);
		check_sample(2'd2, 14'd14746, 14'd0, 14'd14746, 14'd16383);
		check_sample(2'd2, 14'd13925, 14'd0, 14'd13926, 14'd0);
		check_sample(2'd2, 14'd13926, 14'd0, 14'd13926, 14'd16383);
		check_sample(2'd2, 14'd13106, 14'd0, 14'd13107, 14'd0);
		check_sample(2'd2, 14'd13107, 14'd0, 14'd13107, 14'd16383);
		check_sample(2'd2, 14'd12287, 14'd0, 14'd12288, 14'd0);
		check_sample(2'd2, 14'd12288, 14'd0, 14'd12288, 14'd16383);
		check_sample(2'd2, 14'd11468, 14'd0, 14'd11469, 14'd0);
		check_sample(2'd2, 14'd11469, 14'd0, 14'd11469, 14'd16383);
		check_sample(2'd2, 14'd10649, 14'd0, 14'd10650, 14'd0);
		check_sample(2'd2, 14'd10650, 14'd0, 14'd10650, 14'd16383);
		check_sample(2'd2, 14'd9829,  14'd0, 14'd9830,  14'd0);
		check_sample(2'd2, 14'd9830,  14'd0, 14'd9830,  14'd16383);
		check_sample(2'd2, 14'd9010,  14'd0, 14'd9011,  14'd0);
		check_sample(2'd2, 14'd9011,  14'd0, 14'd9011,  14'd16383);
		check_sample(2'd2, 14'd8191,  14'd0, 14'd8192,  14'd0);
		check_sample(2'd2, 14'd8192,  14'd0, 14'd8192,  14'd16383);

		// Waveform command values.
		check_decode(8'h04, 32'd0, 1'b1, 2'd0, 14'd12288);
		check_decode(8'h04, 32'd1, 1'b1, 2'd1, 14'd12288);
		check_decode(8'h04, 32'd2, 1'b1, 2'd2, 14'd12288);

		// Duty command values and their exact rise addresses.
		check_decode(8'h05, 32'd10, 1'b1, 2'd1, 14'd14746);
		check_decode(8'h05, 32'd15, 1'b1, 2'd1, 14'd13926);
		check_decode(8'h05, 32'd20, 1'b1, 2'd1, 14'd13107);
		check_decode(8'h05, 32'd25, 1'b1, 2'd1, 14'd12288);
		check_decode(8'h05, 32'd30, 1'b1, 2'd1, 14'd11469);
		check_decode(8'h05, 32'd35, 1'b1, 2'd1, 14'd10650);
		check_decode(8'h05, 32'd40, 1'b1, 2'd1, 14'd9830);
		check_decode(8'h05, 32'd45, 1'b1, 2'd1, 14'd9011);
		check_decode(8'h05, 32'd50, 1'b1, 2'd1, 14'd8192);

		// Invalid commands and values must retain the current configuration.
		check_decode(8'h04, 32'd3,  1'b0, 2'd1, 14'd12288);
		check_decode(8'h05, 32'd12, 1'b0, 2'd1, 14'd12288);
		check_decode(8'h06, 32'd50, 1'b0, 2'd1, 14'd12288);

		if (errors == 0)
			$display("TEST PASSED: waveform generator and command decoder");
		else
			$display("TEST FAILED: %0d error(s)", errors);

		$finish;
	end

endmodule
