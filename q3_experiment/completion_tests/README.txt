These tests use the DDR MLP1 bitstream recorded in ../artifacts.txt.
The recorded runs used the 2025.1.1 DDR BSP and ARM GCC. Build the DDR platform as described in the root README, load the AMD tools, and run from this directory in PowerShell. Set ARM_GCC if the compiler is outside PATH. Pass -Port COMx if your board uses another UART port.

python build_tests.py
powershell -ExecutionPolicy Bypass -File measure.ps1 -Mode flush_off
powershell -ExecutionPolicy Bypass -File measure.ps1 -Mode continuous
powershell -ExecutionPolicy Bypass -File measure.ps1 -Mode spaced
powershell -ExecutionPolicy Bypass -File measure.ps1 -Mode interrupt
powershell -ExecutionPolicy Bypass -File measure.ps1 -Mode flush_on

Each capture opens COM3 at 115200 8N1, resets the connected board and programs the existing DDR bitstream, runs the selected ELF, and writes a timestamped text file. Close other serial terminals first.

flush_off.c and flush_on.c are snapshots of the Vitis application source used to compile their respective executables. Only FLUSH_CACHE differs. They compare each prediction to both the digit label and the golden prediction. Their throughput is calculated from summed per-image timers.

continuous.c, spaced.c and interrupt.c are the tested sources derived from ../bench.c. Each uses the same DDR hardware, cache flush, dataset, -O0 packer, scoring and timer boundaries. POLICY controls completion.inc. Continuous and spaced modes count accepted-by-software AP_CTRL reads inside the completion loop. The spaced mode inserts a 256-iteration ARM decrement/branch loop after an unsuccessful read. Interrupt mode enables ap_done in the IP, routes SPI 61 through the GIC, waits with WFE, and acknowledges the HLS interrupt status in the handler. The status-read counter excludes handler MMIO and the startup idle check. An interrupt acknowledgment still accesses the IP.

The first pass times individual stages; the second times the full 5000-image batch. UART printing and scoring take place outside both timing windows. Compare the batch throughputs between policies. One batch per policy was recorded. CPU utilization and power were not measured.
