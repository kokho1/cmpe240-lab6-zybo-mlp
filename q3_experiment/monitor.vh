always @(posedge ap_clk) begin
 if (gmem_ARVALID && gmem_ARREADY) $display("TRACE AR t=%0t addr=%h len=%0d size=%0d", $time,gmem_ARADDR,gmem_ARLEN,gmem_ARSIZE);
 if (gmem_RVALID && gmem_RREADY) $display("TRACE R t=%0t last=%b", $time,gmem_RLAST);
 if (AESL_inst_mlp_top.ap_done) begin
    $display("TRACE DONE t=%0t", $time);
    $finish;
 end
end
