# Precision study results (Solution 1, Zybo Z7-10, 100 MHz, 5000 images, threshold 128)

One folder per design point. Reports are copies from the tool runs (no build files).

| Folder | Widths changed | Built with | C-sim acc. | Board acc. | IP compute (board) |
|---|---|---|---|---|---|
| `base`   | none (original)            | Vitis/Vivado GUI | 92.00 % | 92.00 % | 204.8 µs |
| `in2`    | input <2,2>                | GUI              | 92.00 % | 92.00 % | 204.7 µs |
| `w8`     | weights <8,2>/<8,3>        | GUI              | 91.98 % | 91.98 % | 204.7 µs |
| `acc12`  | accumulator <12,7>         | GUI              | 91.08 % | 91.08 % | 204.7 µs |
| `act9`   | activation <9,4>           | Tcl flow         | 91.46 % | 91.46 % | 203.6 µs |
| `w6`     | weights 6 (first failing)  | Tcl flow, HLS    | 86.50 % | –       | –        |
| `acc11`  | accumulator <11,7> (first failing) | Tcl flow, HLS | 86.96 % | – | – |
| `act8`   | activation <8,4> (first failing)   | Tcl flow, HLS | 90.28 % | – | – |
| `in16_1` | input <16,1> (first failing)       | Tcl flow, HLS | 0.08 %  | – | – |

Files in each folder:
- `csim.log` / `hls.log` – widths compiled in and C-simulation accuracy
- `csynth.rpt` – HLS latency and resource estimates
- `cosim.rpt` – C/RTL co-simulation result and latency
- `utilization.rpt`, `utilization_hier.rpt`, `timing.rpt` – Vivado post-implementation resources (system and `mlp_top_0`) and WNS
- `board_given_main.txt` – board run with the provided ARM program (includes Match C simulation 5000/5000)
- `board_group_main.txt` – board run with the group ARM program (timer checked against the UART)

`sweep_results.csv` – all 28 tested widths (C simulation, one family at a time).

Note: GUI builds use an AXI SmartConnect between PS and IP, the Tcl flow an AXI Interconnect,
so compare the `mlp_top_0` rows in `utilization_hier.rpt` for the effect of the widths.
