# Q3 wiring recovered from the saved DDR XSA (design_1.hwh).
set_property -dict [list CONFIG.PCW_USE_S_AXI_HP0 {1} CONFIG.PCW_S_AXI_HP0_DATA_WIDTH {64} CONFIG.PCW_USE_FABRIC_INTERRUPT {1} CONFIG.PCW_IRQ_F2P_INTR {1}] [get_bd_cells ps7]

create_bd_cell -type ip -vlnv xilinx.com:ip:smartconnect:1.0 axi_smc
set_property CONFIG.NUM_SI 1 [get_bd_cells axi_smc]
create_bd_cell -type ip -vlnv xilinx.com:ip:axi_interconnect:2.1 axi_mem_intercon
set_property -dict [list CONFIG.NUM_SI 1 CONFIG.NUM_MI 1] [get_bd_cells axi_mem_intercon]
create_bd_cell -type ip -vlnv xilinx.com:ip:proc_sys_reset:5.0 rst_ps7

connect_bd_intf_net [get_bd_intf_pins ps7/M_AXI_GP0] [get_bd_intf_pins axi_smc/S00_AXI]
connect_bd_intf_net [get_bd_intf_pins axi_smc/M00_AXI] [get_bd_intf_pins mlp_top_0/s_axi_CTRL]
connect_bd_intf_net [get_bd_intf_pins mlp_top_0/m_axi_gmem] [get_bd_intf_pins axi_mem_intercon/S00_AXI]
connect_bd_intf_net [get_bd_intf_pins axi_mem_intercon/M00_AXI] [get_bd_intf_pins ps7/S_AXI_HP0]
connect_bd_net [get_bd_pins mlp_top_0/interrupt] [get_bd_pins ps7/IRQ_F2P]
connect_bd_net [get_bd_pins ps7/FCLK_RESET0_N] [get_bd_pins rst_ps7/ext_reset_in]
foreach pin {ps7/M_AXI_GP0_ACLK ps7/S_AXI_HP0_ACLK mlp_top_0/ap_clk rst_ps7/slowest_sync_clk axi_smc/aclk axi_mem_intercon/ACLK axi_mem_intercon/S00_ACLK axi_mem_intercon/M00_ACLK} {
    connect_bd_net [get_bd_pins ps7/FCLK_CLK0] [get_bd_pins $pin]
}
foreach pin {mlp_top_0/ap_rst_n axi_smc/aresetn axi_mem_intercon/ARESETN axi_mem_intercon/S00_ARESETN axi_mem_intercon/M00_ARESETN} {
    connect_bd_net [get_bd_pins rst_ps7/peripheral_aresetn] [get_bd_pins $pin]
}

# The tested XSA maps the first 512 MiB through HP0.
assign_bd_address -offset 0x00000000 -range 0x20000000 -target_address_space [get_bd_addr_spaces mlp_top_0/Data_m_axi_gmem] [get_bd_addr_segs ps7/S_AXI_HP0/HP0_DDR_LOWOCM]
