`ifndef CEREBRAS_SIM_STUBS_V
`define CEREBRAS_SIM_STUBS_V

// Simulation-only SRAM fallback used when WEIGHT_RES excludes the flattened
// OpenRAM wrapper/model definitions.
module sram_1024b_2048_1rw_freepdk45_sram_1024x2048_8h_top (
    clk0,
    csb0,
    web0,
    addr0,
    din0,
    dout0,
    pwrbus_ram_pd
);

    parameter DATA_WIDTH = 1024;
    parameter ADDR_WIDTH = 11;
    parameter RAM_DEPTH = 1 << ADDR_WIDTH;

    input clk0;
    input csb0;
    input web0;
    input [ADDR_WIDTH-1:0] addr0;
    input [DATA_WIDTH-1:0] din0;
    output reg [DATA_WIDTH-1:0] dout0;
    input [3:0] pwrbus_ram_pd;

    reg [DATA_WIDTH-1:0] mem [0:RAM_DEPTH-1];
    reg csb0_reg;
    reg web0_reg;
    reg [ADDR_WIDTH-1:0] addr0_reg;
    reg [DATA_WIDTH-1:0] din0_reg;
    integer i;

    initial begin
        dout0 = {DATA_WIDTH{1'b0}};
        for (i = 0; i < RAM_DEPTH; i = i + 1)
            mem[i] = {DATA_WIDTH{1'b0}};
    end

    // Match the single-port OpenRAM model timing closely enough for Verilator:
    // sample controls on the rising edge, then perform the read/write on the
    // falling edge.
    always @(posedge clk0) begin
        csb0_reg <= csb0;
        web0_reg <= web0;
        addr0_reg <= addr0;
        din0_reg <= din0;
    end

    always @(negedge clk0) begin
        if (!csb0_reg && !web0_reg) begin
            mem[addr0_reg] <= din0_reg;
        end else if (!csb0_reg && web0_reg) begin
            dout0 <= mem[addr0_reg];
        end
    end

endmodule

`endif
