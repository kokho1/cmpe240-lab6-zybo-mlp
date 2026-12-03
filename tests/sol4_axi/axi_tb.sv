`timescale 1ns/1ps
module axi_lite_tb;
    reg clk=0, rst_n=0;
    always #5 clk=~clk;
    reg awvalid=0, wvalid=0, arvalid=0;
    reg [7:0] awaddr=0, araddr=0;
    reg [31:0] wdata=0;
    wire awready,wready,bvalid,arready,rvalid;
    wire [31:0] rdata;
    wire [1:0] bresp,rresp;
    mlp_top dut (
        .ap_clk(clk), .ap_rst_n(rst_n),
        .s_axi_CTRL_AWVALID(awvalid), .s_axi_CTRL_AWREADY(awready), .s_axi_CTRL_AWADDR(awaddr),
        .s_axi_CTRL_WVALID(wvalid), .s_axi_CTRL_WREADY(wready), .s_axi_CTRL_WDATA(wdata), .s_axi_CTRL_WSTRB(4'hf),
        .s_axi_CTRL_BVALID(bvalid), .s_axi_CTRL_BREADY(1'b1), .s_axi_CTRL_BRESP(bresp),
        .s_axi_CTRL_ARVALID(arvalid), .s_axi_CTRL_ARREADY(arready), .s_axi_CTRL_ARADDR(araddr),
        .s_axi_CTRL_RVALID(rvalid), .s_axi_CTRL_RREADY(1'b1), .s_axi_CTRL_RRESP(rresp), .s_axi_CTRL_RDATA(rdata)
    );
    task write_reg(input [7:0] addr, input [31:0] value);
        @(negedge clk); awaddr=addr; awvalid=1;
        do @(posedge clk); while (!awready);
        @(negedge clk); awvalid=0; wdata=value; wvalid=1;
        do @(posedge clk); while (!wready);
        @(negedge clk); wvalid=0;
        do @(posedge clk); while (!bvalid);
        if (bresp!==0) $fatal(1,"AXI write error");
    endtask
    task read_reg(input [7:0] addr, output [31:0] value);
        @(negedge clk); araddr=addr; arvalid=1;
        do @(posedge clk); while (!arready);
        @(negedge clk); arvalid=0;
        do @(posedge clk); while (!rvalid);
        if (rresp!==0) $fatal(1,"AXI read error");
        value=rdata;
    endtask

    integer cycles = 0, start_cycle = 0;
    reg last_start = 0;
    always @(posedge clk) begin
        cycles = cycles + 1;
        if (dut.ap_start && !last_start) start_cycle = cycles;
        if (dut.ap_done) $display("CORE_CYCLES %0d", cycles-start_cycle);
        last_start = dut.ap_start;
    end
    string path;
    integer fd, label_digit, expected, i, w;
    reg [31:0] value, word;
    initial begin
        if (!$value$plusargs("vectors=%s",path)) path="q4_vectors.txt";
        fd=$fopen(path,"r");
        if (!fd) $fatal(1,"Cannot open packed images");
        repeat(10) @(negedge clk);
        rst_n=1;
        for(i=0;i<20;i=i+1) begin
            if ($fscanf(fd,"%d %d",label_digit,expected)!=2) $fatal(1,"Incomplete image header");
            for(w=0;w<25;w=w+1) begin
                if ($fscanf(fd,"%d",word)!=1) $fatal(1,"Missing image word");
                write_reg('h80+4*w,word);
            end
            write_reg('h00,1);
            do read_reg('h00,value); while (value[1]!==1'b1);
            read_reg('h10,value);
            if (value!==expected) $fatal(1,"Image %0d returned %0d, expected %0d",i,value,expected);
            $display("Image %0d: got %0d, expected %0d",i,value,expected);
        end
        $display("AXI-Lite RTL PASS: 20/20 reference digits");
        $finish;
    end
    initial begin
        repeat(250000) @(posedge clk);
        $fatal(1,"Accelerator timed out");
    end
endmodule
