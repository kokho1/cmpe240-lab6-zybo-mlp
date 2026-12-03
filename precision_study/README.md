# Precision study – how to run it

## Before you start (once)

1. Use AMD Vivado and Vitis 2025.2 with Zynq-7000 support for the scripted rebuild. The archived GUI runs used 2025.1.1.
2. Install the board USB driver: run this file as administrator
   `C:\Xilinx\2025.1\data\xicom\cable_drivers\nt64\digilent\install_digilent.exe`
3. Install PuTTY.

## Every time you open a Command Prompt

4. Go to this folder:
   ```
   cd /d <path to the repo>\precision_study
   ```
5. Load the Xilinx tools:
   ```
   call C:\AMDDesignTools\2025.2\Vivado\settings64.bat
   ```
   Use the installation directory on your machine. Confirm that both `xtclsh` and `vitis-run` are on PATH.
6. Close Vivado and Vitis if they are open (the build needs the memory).

## Build one design point

7. Type one line. Pick the type and the number of bits:
   ```
   xtclsh prec.tcl weight 8
   xtclsh prec.tcl acc 12
   xtclsh prec.tcl act 9
   xtclsh prec.tcl input 2
   xtclsh prec.tcl base
   ```
   - `weight 8` = weights 8 bits, `acc 12` = accumulator 12 bits, and so on.
   - `base` = the original design.
8. Wait about 30 minutes. The window stays quiet while it works.
9. When it ends, it prints the accuracy and `built`.

Only want the accuracy (10 minutes, no board)? Add `hls` at the end:
```
xtclsh prec.tcl weight 6 hls
```

After Vivado exports the XSA, the script uses the same Vitis standalone application builder as Solutions 1–4. It puts `app.elf`, `board.bit` and `ps7_init.tcl` in `runs/<name>/`. The default ARM application matches the group runs. To reproduce the separate baseline comparison against all 5,000 C predictions, run the following in the same command prompt. It uses the earlier ARM application in `sw/reference/main.c` and the predictions from that design's C simulation.

```bat
set PRECISION_REFERENCE=1
xtclsh prec.tcl base
set PRECISION_REFERENCE=
```

For the input-range failure, use `xtclsh flow.tcl in16_1 "-DIN_W=16 -DIN_I=1" hls`. The ordinary `prec.tcl input` command keeps two integer bits.

## Run it on the board

10. Connect the Zybo: jumper JP5 on JTAG, USB cable in, power ON.
11. Find the COM port: Device Manager → Ports → USB Serial Port (COMx).
12. Open PuTTY: Serial, COMx, speed 115200, then Open.
13. Type (use the same name the build printed, e.g. `w8`, `acc12`, `act9`, `in2`, `base`):
    ```
    xtclsh flow.tcl board w8
    ```
14. After about 1 minute PuTTY shows the accuracy and the times.

## Where the results are

15. Everything for one point is in `runs\<name>\`, for example `runs\w8\`:
    - `hls.log` – accuracy from C simulation
    - `hls\hls\syn\report\csynth.rpt` – HLS latency and resources
    - `utilization.rpt` – Vivado resources (LUT, FF, BRAM, DSP)
    - `timing.rpt` – WNS

## What you should see

| Command | Accuracy |
|---|---|
| `prec.tcl base` | 92.00 % |
| `prec.tcl input 2` | 92.00 % |
| `prec.tcl weight 8` | 91.98 % |
| `prec.tcl acc 12` | 91.08 % |
| `prec.tcl act 9` | 91.46 % |
| `prec.tcl weight 6 hls` | 86.50 % (fails) |

On the board the IP takes about 204.7 µs per image (act 9: about 203.6 µs).

## If something goes wrong

- No COM port → do step 2 again, unplug and replug the board.
- Board not found → close the Vitis IDE (it may be using the board), check JP5 and power.
- Very slow → close Vivado, Vitis and Chrome, run only one build at a time.


## Repeat the full precision sweep

From this directory on Windows, run the following with WSL Ubuntu and `g++` installed. Adjust the Vitis path to match your installation.

```powershell
wsl env XILINX_VITIS=/mnt/c/AMDDesignTools/2025.2/Vitis bash csim_sweep.sh
```

The script compiles each configuration and writes 28 rows to `csim_sweep/results.csv`. Compare these with `results/sweep_results.csv`. Each row uses 5,000 images. A drop greater than one percentage point from 92.00% is a failing width.
