module WaveformCommandDecoder(
	input [7:0] command,
	input [31:0] data,
	input [1:0] current_wave_type,
	input [13:0] current_rect_rise_addr,

	output reg command_accepted,
	output reg [1:0] next_wave_type,
	output reg [13:0] next_rect_rise_addr
	);

	localparam [1:0] WAVE_SINE      = 2'd0;
	localparam [1:0] WAVE_TRIANGLE  = 2'd1;
	localparam [1:0] WAVE_RECTANGLE = 2'd2;

	// The rise addresses use round(duty * 16384 / 100) high samples.
	// At 50%, address 8192 reproduces the supplied square-wave MIF exactly.
	always @(*) begin
		command_accepted = 1'b0;
		next_wave_type = current_wave_type;
		next_rect_rise_addr = current_rect_rise_addr;

		case (command)
			8'h04: begin
				case (data)
					32'd0: begin
						next_wave_type = WAVE_SINE;
						command_accepted = 1'b1;
					end
					32'd1: begin
						next_wave_type = WAVE_TRIANGLE;
						command_accepted = 1'b1;
					end
					32'd2: begin
						next_wave_type = WAVE_RECTANGLE;
						command_accepted = 1'b1;
					end
					default: begin
						command_accepted = 1'b0;
					end
				endcase
			end

			8'h05: begin
				case (data)
					32'd10: begin next_rect_rise_addr = 14'd14746; command_accepted = 1'b1; end
					32'd15: begin next_rect_rise_addr = 14'd13926; command_accepted = 1'b1; end
					32'd20: begin next_rect_rise_addr = 14'd13107; command_accepted = 1'b1; end
					32'd25: begin next_rect_rise_addr = 14'd12288; command_accepted = 1'b1; end
					32'd30: begin next_rect_rise_addr = 14'd11469; command_accepted = 1'b1; end
					32'd35: begin next_rect_rise_addr = 14'd10650; command_accepted = 1'b1; end
					32'd40: begin next_rect_rise_addr = 14'd9830;  command_accepted = 1'b1; end
					32'd45: begin next_rect_rise_addr = 14'd9011;  command_accepted = 1'b1; end
					32'd50: begin next_rect_rise_addr = 14'd8192;  command_accepted = 1'b1; end
					default: begin
						command_accepted = 1'b0;
					end
				endcase
			end

			default: begin
				command_accepted = 1'b0;
			end
		endcase
	end

endmodule
