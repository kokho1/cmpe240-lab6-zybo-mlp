# Precision study – how to run it

## Before you start (once)

1. Install AMD Vivado + Vitis 2025.1 (or 2025.2) with Zynq-7000 support.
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
   call C:\Xilinx\2025.1\Vivado\settings64.bat
   ```
   (If it says "The system cannot find the path specified", ignore it.)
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
