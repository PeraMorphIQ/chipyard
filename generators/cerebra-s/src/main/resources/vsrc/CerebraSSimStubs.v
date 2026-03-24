`ifndef CEREBRAS_SIM_STUBS_V
`define CEREBRAS_SIM_STUBS_V

// Simulation-only SRAM fallback used when WEIGHT_RES excludes foundry wrapper RTL.
module sram_1024b_2048_1rw_freepdk45_sram_1024x2048_8h_top (
    clk0,
    csb0,
    web0,
    addr0,
    din0,
    dout0,
    pwrbus_ram_pd
);

    input clk0;
    input csb0;
    input web0;
    input [10:0] addr0;
    input [2047:0] din0;
    output [2047:0] dout0;
    input [3:0] pwrbus_ram_pd;

    // Behavioral fallback: no storage model, deterministic zero read data.
    assign dout0 = 2048'b0;

endmodule

`endif
