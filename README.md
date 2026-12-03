# CMPE 240 Lab 6 – Q2 design points on the Zybo Z7-10

Each design point (sol1, sol2, sol3, and any new one) uses the same wrapper, ARM app and scripts.
Only `src/mlpN.cpp` differs. Solution 3 also uses `src/weights3.h`.

The same three solutions built step by step in the Vitis/Vivado GUIs (with board results) are in [`gui_flow/`](gui_flow/README.md).

| Point | Core file | Layer 1 | Layer 2 | Loop style |
|---|---|---|---|---|
| sol1 | `src/mlp1.cpp` | 1 lane | 1 lane | one loop per neuron |
| sol2 | `src/mlp2.cpp` | 16 lanes | 5 lanes | one loop per neuron |
| sol3 | `src/mlp3.cpp` + `src/weights3.h` | 28 lanes | 5 lanes | one pipelined loop per layer |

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
- **Digilent Zybo Z7-10 board files** installed in Vivado (`build_hw.tcl` stops with a message if they are missing).
- Zybo boot jumper (JP5) on **JTAG**, USB cable on the PROG/UART port.

## Build and run one design point

In `cmd` (not PowerShell):

```
call C:\Xilinx\<version>\Vitis\settings64.bat
cd /d C:\CMPE240Lab\lab6_q2\lab6_q2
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

Repeat with `sol2`, `sol3`.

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
- IP base address fixed at **0x43C00000** in `build_hw.tcl`, so `main.c` doesn't depend on BSP macro names.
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
- The app also prints pack, write and read times separately, the `XTime_GetTime` overhead, and min/max compute time.
- Every prediction is compared with the C-simulation prediction (`golden_pred`). Any mismatch is printed.

Expected over 5000 images: accuracy 92.00% and 5000/5000 matching C simulation, for every solution.
