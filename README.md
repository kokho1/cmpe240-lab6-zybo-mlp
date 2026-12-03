# CMPE 240 Lab 6 on the Zybo Z7-10

The [lab report](report.pdf) includes the board measurements, precision study and DDR comparison. [LaTeX source](Lab6.tex).

Each design point (sol1 through sol4) uses the same wrapper, ARM app and scripts.
Only `src/mlpN.cpp` differs. Solutions 3 and 4 also use `src/weights3.h`.

| Point | Core file | Layer 1 | Layer 2 | Loop style |
|---|---|---|---|---|
| sol1 | `src/mlp1.cpp` | 1 lane | 1 lane | one loop per neuron |
| sol2 | `src/mlp2.cpp` | 16 lanes | 5 lanes | one loop per neuron |
| sol3 | `src/mlp3.cpp` + `src/weights3.h` | 28 lanes | 5 lanes | one pipelined loop per layer |
| sol4 | `src/mlp4.cpp` + `src/weights3.h` | 56 lanes, dual-port weight banks | 5 lanes | two rows per first-layer group |

## Folder layout

```
lab6_q2/
  src/                 HLS sources, testbench, weights, x_test.dat, y_test.dat
  run_sol1.tcl ...     Vitis HLS: csim (5000 images), csynth, cosim (20 images), export IP
  vivado/build_hw.tcl  Vivado: PS7 + IP on M_AXI_GP0, bitstream, reports, XSA
  sw/src/main.c        ARM bare-metal app (same for every design point)
  sw/src/test_data.h   5000 test images (raw pixels), labels, C-sim predictions
  sw/make_test_data.py regenerates test_data.h (optional argument: number of images)
  sw/golden_pred.txt   C-sim predictions, identical for sol1, sol2, sol3
  sw/build_sw.py       Vitis: platform + app
  run_board.tcl        xsdb: program FPGA, init PS, download and run the app
  build_point.bat      runs HLS -> Vivado -> Vitis for one design point
```

## Requirements

- Vitis HLS, Vivado and Vitis (2025.2 per the handout).
- The Tcl build reads the Digilent Zybo Z7-10 preset from the included `board_files` directory.
- Zybo boot jumper (JP5) on **JTAG**, USB cable on the PROG/UART port.

## Build and run one design point

In an AMD tools command prompt, change to the folder containing `build_point.bat`:

```
cd /d "<path to your checkout>"
build_point.bat sol1
```

Or step by step:

```
vitis-run --mode hls --tcl run_sol1.tcl
vivado -mode batch -source vivado/build_hw.tcl -tclargs sol1
vitis -s sw/build_sw.py sol1
```

Then open a serial terminal on the board's COM port (115200 8N1) and run:

```
xsdb run_board.tcl sol1
```

Repeat with `sol2`, `sol3` or `sol4`. Use an AMD tools command prompt for your installed release and run the commands from the checkout root.

## What each step produces (Q2 items)

| Q2 item | Where |
|---|---|
| (a) HLS latency, clock period | `solN/hls/syn/report/csynth.rpt` |
| (b) Post-implementation DSP, BRAM, LUT, FF | `reports/solN_utilization.rpt` (per block: `_utilization_hier.rpt`) |
| (b) WNS | `reports/solN_timing.rpt` (also printed at the end of the Vivado log) |
| (c) Time per image, compute and total | UART output |
| (d) Accuracy, number of images | UART output (5000 images) |

## Hardware

- Zynq PS7 with the Zybo Z7-10 preset. FCLK_CLK0 = 100 MHz, the same as the HLS clock (10 ns).
- `mlp_top` connected through M_AXI_GP0 → AXI interconnect → `s_axi_CTRL` (AXI-Lite).
- IP base address fixed at **0x43C00000** in `build_hw.tcl`, and the ARM application reads the matching BSP base-address macro.
- IP interrupt not connected (Q2 uses polling).

Register map (from the HLS driver header `xmlp_top_hw.h`, the same for every solution):

| Offset | Register |
|---|---|
| 0x00 | CTRL: bit 0 ap_start, bit 1 ap_done (clear on read), bit 2 ap_idle |
| 0x10 | pred |
| 0x80–0xE0 | img[0..24] |

## ARM app: what is measured

For each image (`XTime_GetTime`, global timer = CPU clock / 2):

```
t0  binarize + pack 784 pixels into 25 words   (threshold 128, pixel p -> word p/32, bit p%32)
t1  25 AXI-Lite writes (img registers)
t2  write ap_start, poll CTRL until ap_done
t3  read pred
t4
```

- **Compute time = t3 − t2**: from the ap_start write to ap_done seen by polling. It includes the start write
  and up to one polling read after the IP finishes.
- **Total time = t4 − t0**: binarize/pack + 25 writes + start/poll + read pred.

The Q2 app checks the digit against the dataset label. It prints the calibrated timer frequency, first five predictions, accuracy, average times and throughput. The baseline reference comparison (5,000/5,000 matching C) was a separate run with the supplied application. Its output is in [board_given_main.txt](precision_study/results/base/board_given_main.txt).

## Board measurements and precision

The [GUI runs](gui_flow/README.md) cover Solutions 1–3 in 2025.1.1. The [Solution 4 reports](reports/sol4/README.md) cover the 56/5 design implemented in Vivado 2025.2. For the [paired Q2 board runs](reports/q2_board), both applications used `sw/src/main.c` at commit `bba7a88`, Vitis 2025.1.1 and GCC 13.3.0 at `-O0`. Sol 3 took 8.634 µs from start to observed completion and 57.637 µs overall. Sol 4 took 5.365 µs and 54.332 µs respectively. Each classified 4,600 of 5,000 images correctly.

In a clean scripted build with 2025.2, the four C simulations gave 92.00% and the four RTL co-simulations passed (20 images each). The Solution 4 rebuild used 3,448 LUTs with 1.860 ns of setup slack. Its archived board build used 3,446 LUTs with 1.584 ns. The report uses the figures for the bitstream that ran on the board.

For the four type-width sweeps and the board-tested builds, follow [precision_study/README.md](precision_study/README.md). The default fixed-point Sol 1 simulation, synthesis and co-simulation records are in [results/base](precision_study/results/base).

## Q3 DDR and interrupt

Use a separate checkout for rebuilding if you want to keep the archived bitstreams. From the checkout root, build the AXI-Lite control with `build_point.bat sol1`. For DDR run:

```bat
vitis-run --mode hls --tcl run_ddr.tcl
vivado -mode batch -source vivado/build_hw.tcl -tclargs ddr
vitis -s sw_ddr/build_sw.py ddr
xsdb run_board.tcl ddr
```

The AXI-Lite registers use GP0. The DDR wrapper reads through HP0 and sends its done interrupt to IRQ_F2P (SPI 61). The DDR block-design connections were reconstructed from the archived XSA. The [original block-design export](q3_experiment/ddr_board_design.tcl) is from Vivado 2025.1.1. Use the archived hardware for comparison with the recorded runs. Tool versions and implementation choices affect area and timing.

For the paired benchmark, build both standalone platforms first. In a Windows terminal with the AMD tools loaded, set `ARM_GCC` to the full path of the installed `arm-none-eabi-gcc.exe` if it is outside PATH. From `q3_experiment`, run `python build.py`. In PowerShell run `.\measure.ps1 -Mode lite -Port COM3` and `.\measure.ps1 -Mode before -Port COM3`; replace COM3 with the board's UART port. Close PuTTY while capturing. The full-batch timer gives the reported interface throughputs. For flush-off/on and polling/interrupt runs follow [completion_tests](q3_experiment/completion_tests/README.txt). Use the same board, image set and ARM optimization level.

After DDR C/RTL co-simulation, run `python q3_experiment/trace.py` with Vivado on PATH to inspect the first image. XSim shows two read bursts of 16 and 9 four-byte transfers.
