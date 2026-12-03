# Solution 4 reports

The board package uses the 56/5 dual-port design. Its post-route Vivado reports sit beside the reports for Solutions 1-3: [timing](../sol4_timing.rpt), [utilization](../sol4_utilization.rpt), and [utilization by module](../sol4_utilization_hier.rpt).

- [C simulation](mlp_top_csim.log) checked 5,000 images and reported 92% accuracy.
- [HLS synthesis](csynth.rpt) estimated 504 cycles for mlp_top.
- The [AXI-Lite XSim test](axi_lite_xsim.log) matched all 20 expected digits and measured 496 internal compute cycles per image.
- The original [Vitis HLS 2025.1 co-simulation](mlp_top_cosim.rpt) failed to launch its simulator snapshot and produced no latency measurement.
- A separate [2025.2 demo co-simulation](demo_2025_2/mlp_top_cosim.rpt) passed and reported 498 cycles per transaction. The [demo synthesis report](demo_2025_2/csynth.rpt) is from that same demo.

The board bitstream was implemented in Vivado 2025.2. Its routed design uses 9 DSPs and 15 BRAM tiles and has 1.584 ns of setup slack at 100 MHz.
