module WaveformGenerator(
	input clk,
	input rstn,
	input [13:0] phase_addr,
	input [13:0] sine_data,
	input [1:0] wave_type,
	input [13:0] rect_rise_addr,

	output reg [13:0] wave_data
	);

	localparam [1:0] WAVE_SINE      = 2'd0;
	localparam [1:0] WAVE_TRIANGLE  = 2'd1;
	localparam [1:0] WAVE_RECTANGLE = 2'd2;

	reg [13:0] phase_addr_d;
	wire [13:0] triangle_data;
	wire [13:0] rectangle_data;

	// This expression exactly matches ROM_14B_TRIANG.mif.
	assign triangle_data = phase_addr_d[13]
		? {~phase_addr_d[12:0], 1'b0}
		: { phase_addr_d[12:0], 1'b0};
	assign rectangle_data = (phase_addr_d >= rect_rise_addr)
		? 14'd16383
		: 14'd0;

	// The sine ROM has one registered-output cycle. Delay the phase address
	// by the same amount, then register the selected waveform to keep the
	// 165MHz sample path short and all waveform latencies equal.
	always @(posedge clk or negedge rstn) begin
		if (!rstn) begin
			phase_addr_d <= 14'd0;
			wave_data <= 14'd8192;
		end
		else begin
			phase_addr_d <= phase_addr;
			case (wave_type)
				WAVE_SINE:      wave_data <= sine_data;
				WAVE_TRIANGLE:  wave_data <= triangle_data;
				WAVE_RECTANGLE: wave_data <= rectangle_data;
				default:        wave_data <= sine_data;
			endcase
		end
	end

endmodule
