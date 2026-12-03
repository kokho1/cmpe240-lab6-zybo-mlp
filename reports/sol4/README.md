# Solution 4 reports

The board package uses the 56/5 dual-port design. Its post-route Vivado reports sit beside the reports for Solutions 1-3: [timing](../sol4_timing.rpt), [utilization](../sol4_utilization.rpt), and [utilization by module](../sol4_utilization_hier.rpt).

- [C simulation](mlp_top_csim.log) checked 5,000 images and reported 92% accuracy.
- [HLS synthesis](csynth.rpt) estimated 504 cycles for mlp_top.
- The [AXI-Lite XSim test](axi_lite_xsim.log) matched all 20 expected digits and measured 496 internal compute cycles per image.

The board bitstream was implemented in Vivado 2025.2. Its routed design uses 9 DSPs and 15 BRAM tiles and has 1.584 ns of setup slack at 100 MHz.
