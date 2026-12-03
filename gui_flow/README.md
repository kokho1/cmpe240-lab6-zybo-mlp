# Q1 and Q2 (Solutions 1 to 3), built in the tool GUIs

Board: Digilent Zybo Z7-10 (xc7z010clg400-1). Tools: Vitis HLS, Vivado and Vitis 2025.1.1.
This folder is the GUI-built version of Solutions 1 to 3. It uses the same HLS sources as the
script flow (`../src`). The files here are what the GUIs saved or exported, so each step can be
repeated from them.

## Folder contents

| Path | Contents |
|---|---|
| `hls/solN/hls_config.cfg` | Vitis HLS component settings for each solution: source files (from `../src`), top function `mlp_top`, part, 10 ns clock, `cosim.argv=20`. Sol 1 uses `mlp1.cpp` + `weights.h`, Sol 2 uses `mlp2.cpp` + `weights.h`, Sol 3 uses `mlp3.cpp` + `weights3.h`. |
| `vivado/design_1.tcl` | Block design exported from Vivado (File > Export > Export Block Design): Zynq PS with the Zybo preset, SmartConnect, Processor System Reset, `mlp_top` IP. FCLK_CLK0 = 100 MHz, IP at 0x43C00000. The same block design is used for all three solutions; only the IP inside changes. |
| `sw/main.c` | ARM application. Uses `../sw/src/test_data.h` (5,000 test images and labels). |
| `screenshots/` | Block design, UART output of each solution, latency vs DSP plot |

Change to the shared sources (`../src`): each design now includes its own weights file.
`mlp1.cpp` and `mlp2.cpp` include `weights.h`; `mlp3.cpp` includes only `weights3.h`, which
now also holds the biases `b1` and `b2`. `mlp.h` no longer includes `weights.h`. The network
and the results are unchanged, and `mlp4.cpp` and `wrapper_ddr.cpp` still compile.

## Steps to reproduce (for solution N = 1, 2 or 3)

### 1. HLS IP (Vitis)
1. File > New Component > HLS. Choose "existing configuration file" and select `hls/solN/hls_config.cfg`.
2. Run C Simulation, C Synthesis, C/RTL Cosimulation and Package.
3. The packaged IP is in `<component>/mlp_top/hls/impl/ip`.

### 2. Hardware (Vivado)
1. Create a project with the Zybo Z7-10 board (Digilent board files).
2. Settings > IP > Repository: add the IP folder from step 1.3.
3. In the Tcl console: `source gui_flow/vivado/design_1.tcl`
4. Sources: right-click `design_1` > Create HDL Wrapper (let Vivado manage it).
5. Generate Bitstream, then File > Export > Export Hardware (include bitstream) to get the XSA.

### 3. Software (Vitis)
1. File > New Component > Platform from the XSA: standalone, ps7_cortexa9_0. Build.
2. File > New Component > Application on that platform. Import `gui_flow/sw/main.c` and
   `sw/src/test_data.h` into `src`. Build.
3. Run settings: Initialization file = `_ide/psinit/ps7_init.tcl` (Vitis may select the HLS driver
   script `mlp_top.tcl` by mistake).

### 4. Run on the board
- Jumper JP5 on JTAG, USB cable on PROG/UART.
- Serial terminal (for example PuTTY) on the board's COM port at 115200 baud.
- Run the application. It prints the measured timer speed, accuracy over 5,000 images, and average
  times for packing, the 25 AXI-Lite writes, IP compute, the total, and the throughput.

## Results (board, 5,000 images)

| | Sol 1 | Sol 2 | Sol 3 |
|---|---|---|---|
| HLS max latency (cycles) | 28,079 | 2,566 | 840 |
| Cosim latency (cycles) | 20,437 | 2,024 | 834 |
| DSP / BRAM | 3 / 17.5 | 7 / 17 | 9 / 15 |
| LUT / FF | 1,938 / 1,941 | 2,576 / 3,192 | 2,946 / 3,627 |
| WNS (ns) | 1.559 | 1.349 | 1.546 |
| Accuracy | 92.00% | 92.00% | 92.00% |
| Pack on ARM (us) | 42.720 | 42.800 | 42.959 |
| 25 writes (us) | 6.076 | 6.076 | 6.077 |
| IP compute (us) | 204.718 | 20.635 | 8.625 |
| Total (us) | 253.750 | 69.748 | 57.897 |
| Throughput (images/s) | 3,941 | 14,337 | 17,272 |
