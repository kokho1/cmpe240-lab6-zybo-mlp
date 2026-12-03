# Lab 6 viva study guide

## What to practice first

Page 3 of the **SJSU Lab 6 handout, “Accelerating an MNIST MLP on the Zynq PL”**, calls for a 20-minute group demo. The TA changes a pragma or design parameter, asks the group to predict latency and resource use **before rebuilding**, then asks for a comparison with the measurement. The check affects the Part B and C marks. The handout also calls for showing the system printing results over UART. The particular changes below are practice questions. The handout leaves the actual change up to the TA.

For your first rehearsal, open [Sol 4](src/mlp4.cpp), its [HLS synthesis report](reports/sol4/csynth.rpt), and its [board UART capture](reports/q2_board/uart-sol4.txt). Have one person point to `L1_ALL` and ask what happens if its requested II goes from 1 to 2. Give an answer out loud before scrolling to the worked example.

**A useful way to answer any change:** “One iteration does ___. There are ___ iterations. This change affects ___ because ___. I expect ___ to go up/down/stay close. The uncertain part is ___. I’ll check ___ in the report.” If the result surprises you, point to the first report row where your assumption broke.

## 1. Follow one image from the ARM to the digit

1. The ARM reads 784 grayscale values. A pixel of 127 becomes 0. A pixel of 128 becomes 1. Bit position `p % 32` in word `p / 32` represents pixel `p`. For example, pixel 33 goes in word 1, bit 1. Pixel 783 goes in word 24, bit 15. That leaves 16 unused high bits in the last word.
2. For Solutions 1–4 the ARM writes the 25 words through GP0 to the accelerator’s AXI-Lite register bank, then writes start. The HLS wrapper joins those words into an 800-bit value. All 784 real inputs are available to the core. Reading 56 pixels in parallel *inside* the core does not mean the ARM sent 56 pixels in one AXI transaction.
3. One hidden neuron has 784 trained weights and one bias. It accumulates 784 weighted inputs, bounds the sum and applies a fixed-point polynomial approximation of sigmoid. There are 25 hidden neurons. Each of the ten output neurons then combines the 25 hidden values with its own weights and bias and applies the activation. The weights and biases are compile-time arrays in the hardware. The ARM sends a new image for each inference.
4. The wrapper finds the largest of the ten scores. Its comparison is a strict `>`, so an exact tie keeps the earlier digit. It returns a single digit in a register; the ten sigmoid scores do not have to sum to one. The ARM polls for completion, reads the digit, checks it against the label and prints results over UART.

**Where would you point on screen?** Start with the packing loop and timer reads in [ARM main](sw/src/main.c), then `UNPACK` and `ARGMAX` in the [AXI-Lite wrapper](src/wrapper.cpp), then one of the four cores. The [block diagram](gui_flow/screenshots/block_design.png) shows the ARM-to-accelerator path. Vitis loads the ARM executable through the debug connection. PuTTY displays the UART text.

## 2. What each solution actually does

### Sol 1 — follow one neuron

`NEURON` visits 35 neurons. For the first 25, `L1_MAC` reads one input and its weight per iteration, with a requested II of 1. For the last ten, `L2_MAC` uses a hidden output and a second-layer weight. Both branches reach the same activation call site. The bias initializes the sum once per neuron. Reinitializing it on every pixel would erase earlier contributions. There are 19,600 weighted terms in layer 1 and 250 in layer 2. This explains why speeding up layer 1 was our first move. [Sol 1 source](src/mlp1.cpp)

### Sol 2 — give the lanes enough reads

In layer 1, `first += 16` selects the next 16 inputs. The core takes the low 16 bits and shifts the remaining image right by 16. The unrolled inner loop uses one weight per lane. With cyclic partition factor 16 along the input index, indices 0–15 land in different logical banks. Indices 0 and 16 go to the same bank at different positions. There are exactly 49 groups per hidden neuron and 1,225 groups across layer 1. Layer 2 uses partial unroll factor 5 and five-way banking for the weights and hidden outputs. Each output needs five groups. [Sol 2 source](src/mlp2.cpp)

### Sol 3 — keep issuing groups across neuron boundaries

The first-layer weights are laid out as `W1r[neuron][image_row][column]`. Complete partition on dimension 3 gives independent column banks. An iteration reads 28 bits and the 28 weights for one row. The layer uses **one continuous loop of 700 groups** (25 neurons × 28 rows). On the last group of a neuron, the code produces its hidden output, advances the neuron and resets the group index. The next neuron uses the same image from the beginning with a different set of weights. One continuous pipeline avoids repeatedly starting and draining a separate group loop for every neuron.

Layer 2 runs a separate continuous loop of 50 groups (10 digits × 5 groups). `W2r[3][2][4]` is the weight from hidden neuron **14** to output digit **3**, since `2*5 + 4 = 14`. The hidden values are arranged as `hidden[5][5]`; partitioning its second dimension lets the five lanes read together. These loops run in order for this core. [Sol 3 source](src/mlp3.cpp)

### Sol 4 — read two rows from the same 28 banks

Layer 1 uses 56 lanes. For group 0, lane 0 reads row 0, column 0, and lane 28 reads row 1, column 0. Both need column bank 0, at two different addresses. The other 27 banks do the same thing. `BIND_STORAGE ... rom_2p impl=bram` requests two read ports per logical weight bank. Group 1 reads rows 2 and 3. After 14 groups the neuron has seen all 784 pixels. Across 25 neurons this is **350 groups**. Layer 2 keeps Sol 3’s five-lane design. [Sol 4 source](src/mlp4.cpp)

**Why did both designs use nine DSPs?** A first-layer pixel has two possible values. Its contribution is either zero or the weight. HLS can realize that choice in logic. More lanes still require more simultaneous weight reads and a wider sum. The Sol 4 HLS hierarchy attributes **2 DSPs to the L1 pipeline and 7 to L2**. Those are pipeline totals, including work on the neuron boundary. The routed design used 500 more LUTs than Sol 3, with the same 9 DSPs and 15 BRAM tiles. A logical bank and a physical BRAM tile count different things. [HLS hierarchy](reports/sol4/csynth.rpt) · [Sol 4 utilization](reports/sol4_utilization.rpt)

## 3. Read the numbers the TA points at

- **Clock period** is the time between clock edges. At 100 MHz that is 10 ns. One hundred cycles take 1 µs. The ARM timer prints roughly 333.3 MHz because it measures time with a different clock.
- **Trip count** is how many iterations execute. **Iteration latency** is how many cycles one iteration takes to finish. **Achieved initiation interval (II)** is the spacing in cycles between starts of successive iterations. If II is 1 and iteration latency is 39, many groups are in flight together.
- **Loop latency** covers the whole loop. At steady II, the span between the first and last starts is exactly `(trip count − 1) × II`. Pipeline filling, draining, control and the tool’s boundary conventions affect the displayed latency. Compare the same row before and after.
- **Top latency** covers one accelerator invocation. **Top interval** describes the spacing between invocations that the hardware can accept. In the archived Sol 4 report, the L1 loop row shows **350 trips, achieved II 1, iteration latency 39, loop latency 387**. Its enclosing pipeline module shows **389 cycles**. The whole `mlp_top` shows **504 cycles and interval 505**. One group per cycle and one image every few hundred cycles can both be true. [Expand the rows in the synthesis report](reports/sol4/csynth.rpt)
- **LUTs** implement logic such as selects and additions. **FFs** store pipeline state. **DSPs** implement selected arithmetic. **BRAM tiles** store data on chip. **WNS** is the worst setup slack in the timing report. Positive setup slack means the routed paths checked met that setup requirement. Read the implementation reports for final area and timing. [Sol 4 routed timing](reports/sol4_timing.rpt)

**Which baseline do I compare with?** These are our Q2 runs at 100 MHz. All four classified 4,600 of 5,000 correctly. The Sol 3/4 pair used the same board and ARM benchmark at `-O0`. Sol 1/2 are the original runs. The [report](report.pdf) gives the full resource table and plot.

- **Sol 1:** 28,079 HLS maximum cycles, 3 DSPs, 17.5 BRAM tiles. Board compute 204.718 µs, total 253.750 µs, 3,941 images/s.
- **Sol 2:** 2,566 HLS maximum cycles, 7 DSPs, 17 BRAM tiles. Board compute 20.635 µs, total 69.748 µs, 14,337 images/s.
- **Sol 3:** 840 HLS cycles, 9 DSPs, 15 BRAM tiles. Board compute 8.634 µs, total 57.637 µs, 17,349.9 images/s. [UART](reports/q2_board/uart-sol3.txt)
- **Sol 4:** 504 HLS cycles, 9 DSPs, 15 BRAM tiles. Board compute 5.365 µs, total 54.332 µs, 18,405.3 images/s. [UART](reports/q2_board/uart-sol4.txt)

**Why does Sol 1 take less board time than its HLS maximum?** The shared neuron loop takes different paths. A hidden neuron processes 784 inputs; an output neuron processes 25. The worst-case HLS estimate is conservative across that loop. C/RTL co-simulation exercised the actual sequence and gave 20,437 cycles for Sol 1 and 2,024 for Sol 2. At 100 MHz these are 204.37 and 20.24 µs, close to their board measurements. For Sol 4, 504 nominal HLS cycles give 5.04 µs. Its separate AXI-Lite XSim test measured 496 internal compute cycles; the board measured 5.365 µs from the ARM start write to observed completion. Say which boundary you measured. [GUI results for Sol 1–3](gui_flow/README.md) · [Sol 4 test description](reports/sol4/README.md)

## 4. Predict the TA’s change before pressing Run

**A. “Change only Sol 4’s L1 pipeline from II=1 to II=2.”** The group width stays 56, and there are still 350 groups. If the achieved II moves from 1 to 2, the span between the first and last group starts grows from 349 to 698 cycles. With similar fill and drain, expect roughly **349 extra cycles**, about **3.49 µs at 100 MHz**. A rough top estimate is 504 + 349 ≈ 853 cycles. Looser scheduling may allow resource sharing, but the explicit 56 lanes and bank layout still exist. An exact DSP or BRAM reduction would be a guess. Check achieved II, loop latency, top latency and binding. The expected prediction digits stay the same.

**B. “Keep Sol 4’s 56 lanes and force single-port weight ROM.”** Pick one column. Both rows need that bank on the same group. A single read port supplies one address each cycle. With one physical copy per bank it takes at least two read cycles per group. Expect pressure on II or a change in the inferred storage organization. Look for a memory-port scheduling warning and inspect the binding report for replication. An unchanged II deserves an explanation of where the extra bandwidth came from. Merely removing the binding directive leaves HLS free to choose two ports again.

**C. “Cut Sol 2’s W1 cyclic factor from 16 to 8. Keep 16 lanes.”** Indices 0 and 8 now land in the same bank. Each bank needs two reads for the group. Two usable read ports per bank could still sustain the old schedule. With one port and no replication, expect a stall or higher II. Check the memory type as well as the bank factor before predicting a slowdown. Fewer logical banks may pack differently into BRAM.

**D. “Change cyclic to block partition on Sol 2 W1.”** The access is 16 consecutive weights from one neuron. Cyclic distributes adjacent addresses across banks. Block partition places contiguous ranges in the same bank, so many lanes now compete for the same block. Expect worse read bandwidth unless HLS finds a different implementation. Show the TA the first group’s bank assignments and the schedule viewer’s load operations.

**E. “Reduce Sol 2 layer 1 from 16 lanes to 8.”** Change the group stride, inner loop bound, group bit width, slice and shift together. For a matched eight-bank design also change `W1`’s partition factor. Each neuron goes from 49 to 98 groups. If II stays 1, layer 1 takes longer and needs a narrower reduction and fewer simultaneous reads. LUTs may fall; total latency includes layer 2 and the wrapper. Changing only the inner bound while still advancing by 16 silently skips half the pixels. Run the accuracy check first.

**F. “Reduce only the unroll factor or remove the pragma.”** First determine whether the outer group loop is pipelined. HLS can infer inner unrolling to reach its outer pipeline target. Fewer physical lanes could mean more cycles per group and lower area, or the tool could produce almost the original schedule. Read achieved II and the operator schedule before reporting an effect. Use explicit group-width changes for an experiment that must actually process fewer inputs together. [AMD pipelining and unrolling example](https://docs.amd.com/r/2025.2-English/Vitis-Tutorials-Vitis-HLS/Optimize-the-design-by-Pipelining-and-Unrolling-loops)

**G. “Give layer 2 more lanes. Will this beat Sol 4?”** Sol 4 spends 387 loop cycles in L1 and 65 in L2. Even removing the entire 65-cycle L2 loop from a 504-cycle invocation would give only about 13% fewer top cycles under that simplified calculation. Real savings will be smaller for a partial speedup at identical other costs. More lanes need more simultaneous hidden/weight reads and potentially more DSPs. For ten lanes, 25 hidden values leave a partial final group. Preserve those five valid terms and guard padding.

**H. “Replace partition with reshape.”** Partition gives independently addressable banks; reshape packs multiple elements into wider words. A wide word can work well if all lanes need aligned adjacent values together. For the two rows in Sol 4, say exactly which weights share an address and how you will obtain both rows. Compare BRAM width/depth utilization, achieved II and LUT cost for extraction. A reshape factor alone does not establish equivalent bandwidth. [AMD directive reference](https://docs.amd.com/r/2025.2-English/ug1399-vitis-hls/HLS-Pragmas)

**I. “Double the PL clock, or tighten the HLS target.”** At a fixed cycle count a higher achieved clock reduces hardware time. Tighter timing may add pipeline stages, change II, increase FFs or fail timing. Changing the HLS target alone leaves the physical PS fabric clock at its configured frequency. Check the PS clock, routed WNS and UART measurement. The ARM packing loop uses its own clock, so end-to-end throughput will not scale in proportion to the PL clock.

**J. “Only change ARM compiler optimization from -O0 to -O2.”** The same bitstream retains its scheduled cycles and FPGA resource counts. Faster packing can reduce total time and make the Sol 3/4 difference more visible. Software start/poll overhead can also change slightly. Rebuild both applications with the same flags, retain the same board and dataset, and compare the packing and compute timer intervals separately.

**K. “Shrink a fixed-point type, or disable the cache flush.”** Both changes can alter the digit. For precision, ask which family changed and whether it lost range or fractional bits. For cache coherency, ask whether the PL reads the latest copy of the image. The measured examples in sections 6 and 7 give different failure signatures. The same 92% baseline by itself cannot diagnose either issue.

## 5. Questions about performance and measurement

**Why did a nearly 38% reduction in compute yield only 6% more images/s?** Sol 4 saved 3.269 µs of compute relative to Sol 3. The ARM still spent about 42.7 µs packing and 6.076 µs writing each image. Total time went from 57.637 to 54.332 µs. Throughput is the reciprocal of total time, so the ratio is 57.637 / 54.332 ≈ 1.061. A useful sanity check is that even instantaneous compute with Sol 4’s other measured costs would leave about 48.97 µs per image, roughly 20.4k images/s for this sequential benchmark.

**At what point do AXI-Lite writes become the bottleneck?** Be specific about what is competing: the 6.076 µs writes are shorter than Sol 3 compute (8.634 µs) and longer than Sol 4 compute (5.365 µs). Sol 4 crosses that transfer-versus-compute threshold. Packing remains the longest single stage overall.

**What do the five timer reads in main measure?** `t0` before packing, `t1` after packing, `t2` after 25 writes, `t3` after observing done, `t4` after reading the digit. Compute is `t3−t2`, including the start write and completion detection. Total is `t4−t0`. Printing the first few images and checking their labels occur after `t4`. The Q3 paired benchmark also uses a separate timer around the whole batch. Use its paired baseline for interface comparisons. [Q2 timer code](sw/src/main.c) · [Q3 batch benchmark](q3_experiment/bench.c)

**Why calibrate with UART?** The first Sol 2 run reported 5.149 µs compute and 1.52 µs for the writes. Both looked about four times too short. At 115200 baud with 8N1, 2,000 transmitted characters take about 0.174 s. Counting ticks over that interval gave about 333.3 MHz on later runs, and the later Sol 2 compute measurement was 20.635 µs. The team did not establish the cause of the first reading. Calibration happens once before inference.

**Which solution would you choose?** For maximum measured throughput among these four with the same accuracy, choose Sol 4. Compared with Sol 3 it spends 500 more LUTs and saves about 3.3 µs per image; both fit the board and used nine DSPs. If LUT headroom for another block matters more than that saving, Sol 3 is a defensible choice. Give the selection criterion first.

## 6. Precision questions

**What does `ap_fixed<W,I>` mean?** In a signed type, `W` is the total number of bits and `I` includes the sign bit. The fractional step is `2^−(W−I)`. For a concrete example, signed `<2,2>` has the four integer values −2, −1, 0, 1. Both binary pixel values fit. Signed `<16,1>` has many fractional bits but tops out just below +1. The default wrap behavior means converting +1 can wrap to −1. The HLS type definition and its overflow mode matter.

**Which changes actually crossed the lab’s threshold?** The baseline was 92.00%. A drop of *more than* one percentage point means a result below 91.00%. The team fixed the threshold at 128 and evaluated 5,000 images per point. Change one family at a time. [All sweep rows with flags, correct counts and accuracy](precision_study/results/sweep_results.csv)

- **Input:** Reducing width down to `<2,2>` kept 92.00%. Reducing the integer range with `<16,1>` gave 0.08%. These are two different input experiments.
- **Weights:** 7 bits passed at 91.02%; 6 bits gave 86.50%. The board-tested 8-bit build scored 91.98% (one fewer correct prediction than baseline).
- **Accumulator:** With seven integer bits, 12 total bits gave 91.08%; 11 gave 86.96%. Keeping fewer fractional bits can change many partial sums before activation.
- **Activation:** With four integer bits, 9 total bits gave 91.46%; 8 gave 90.28%. Quantizing a hidden output also changes the inputs seen by layer 2.

**What resources did we actually save?** In the accelerator instance, baseline used 1,452 LUTs, 1,319 FFs, 17.5 BRAM tiles and 3 DSPs. The 8-bit weight build used 1,408 LUTs, 1,237 FFs, 9.5 tiles and 3 DSPs. Saving eight tiles for one lost correct label is why this point is interesting. Compare the same hierarchical instance on both runs. The Q2 whole-design totals include additional system logic. [Precision reports and board evidence](precision_study/results)

**Does a passing C simulation mean the precision point passes the assignment?** Read the accuracy line. The functional test can complete even for a low-accuracy configuration, and the sweep explicitly records failing points. The lab’s baseline-relative threshold is evaluated from the result, separately from the simulator exit code. A single label changes a 5,000-image accuracy by 0.02 percentage points. [Precision testbench](precision_study/src/tb_precision.cpp)

## 7. AXI-Lite, DDR, cache and interrupt questions

**Who initiates which transfer?** In Q2, the ARM issues each 32-bit write over GP0. At accelerator base `0x43C00000`, the image register window starts at offset `0x80` and ends at `0xE0`. Control is at `0x00`; writing bit 0 starts the IP and reading bit 1 indicates done. The ARM reads the predicted digit at `0x10`. A port is the communication interface. An offset selects one register reached through it. [AXI-Lite ARM program](sw/src/main.c)

**In Q3, who knows the DDR buffer address?** The ARM packs the same 25 words into its buffer, flushes it, writes the pointer’s low and high halves at control offsets `0x10` and `0x14`, then writes start. The accelerator now knows the address. Its AXI master requests data through the PS HP0 port, and the memory subsystem returns the words. The predicted digit comes back through the control register map at `0x1C`. The first word is at the supplied address; word 24 is 96 bytes later. [DDR wrapper](src/wrapper_ddr.cpp) · [DDR register map](sw_ddr/src/xmlp_top_hw.h)

**Did the FPGA fetch a whole image in one cycle?** The saved RTL trace shows two read address requests, with `ARLEN=15` and `8`. AXI encodes length as beats minus one: 16 + 9 = 25 beats. `ARSIZE=2` means four bytes per beat. That accounts for 100 bytes. Look for the two `RLAST` events. This trace demonstrates bursting at the observed interface; real DDR service time can vary. [First-image AXI trace](q3_experiment/first_image_trace.txt)

**Did DDR pay off?** The paired Q3 runs used Sol 1 and the same packer. AXI-Lite gave 4,093.90 images/s and DDR 4,176.45 images/s, a 2.02% gain. The 25 writes took 6.087 µs. DDR setup took 0.527 µs to flush and 0.462 µs to write the pointer. The actual DDR fetch is inside the 205.113 µs start-to-completion interval. Both interfaces matched 5,000 golden predictions; 4,600 matched the labels. [AXI-Lite UART](q3_experiment/uart-lite-20261201-173528.txt) · [DDR UART](q3_experiment/uart-before-20261201-173601.txt)

**What did the new interface cost?** The whole DDR design used 755 more LUTs and 1,128 more FFs, 0.5 fewer BRAM tiles and the same 3 DSPs. The HP0 interconnect itself used 213 LUTs and 321 FFs. The accelerator also grew because it now has AXI master logic. Avoid attributing the entire area difference to the interconnect. [AXI-Lite hierarchy](q3_experiment/sol1_utilization_hier.rpt) · [DDR hierarchy](q3_experiment/ddr_utilization_hier.rpt)

**Why can an accelerator read yesterday’s pixels from the right address?** The ARM may still hold this image in a dirty cache line. The PL reads DDR through HP0 and can see the older memory contents. The ARM uses `Xil_DCacheFlushRange((UINTPTR)image_ddr, sizeof(image_ddr))` before start. Removing it gave 4,534 golden mismatches and 9.60% label accuracy. Restoring it gave zero mismatches and 92.00% accuracy. The mismatch count compares predictions against C; accuracy compares predictions against labels. [Flush-off and flush-on captures](q3_experiment/completion_tests)

**What changed when we used an interrupt?** Continuous polling repeatedly reads the status register. In interrupt mode, the accelerator signals the PS interrupt controller; the handler acknowledges completion and sets a flag so the waiting ARM code can continue. Polling made 5,310,148 status reads on 5,000 images at 4,176.01 images/s. Interrupt mode processed 5,000 interrupts, made zero **completion-loop** status reads and ran at 4,168.84 images/s. The handler still accesses interrupt registers. The measured benefit was eliminating repeated polling traffic; throughput was 0.17% lower in that run. [Handler and wait loop](q3_experiment/completion_tests/completion.inc) · [Interrupt UART](q3_experiment/completion_tests/uart-interrupt-20261202-225229.txt)

## 8. Run a mock viva with the tools open

**Before the clock starts:** Use a practice project with the correct IP and a working baseline. Save the original timing and utilization reports. Open the matching core, HLS synthesis report, Vivado timing/utilization, Vitis launch configuration and serial terminal. Check the local COM port, 115200 baud, 8N1. Each packaged accelerator is called `mlp_top`; give each practice project its own IP repository so you can tell which one you built.

1. **Minutes 0–3: show the baseline.** Run the matching bitstream and ELF. Identify the dataset size, accuracy, compute and total time on UART. Pick a pixel and trace its path to the core.
2. **Minutes 3–5: make a prediction on paper.** Record the one change, loop name, trip count, requested and achieved II before the change, expected bottleneck, expected latency and direction of resource change. Say whether you expect the numerical output to change.
3. **Start rebuilding as soon as the prediction is recorded.** In Vitis HLS edit the actual source or directive used by the component and rerun C synthesis. Check the loop hierarchy and any II warnings. Run C simulation when arithmetic, indexing or bit widths changed. C/RTL co-simulation adds a cycle-based RTL check. A passing testbench on sampled images and positive routed timing answer different questions.
4. **For a board comparison, propagate the new hardware all the way through.** Package IP, update the IP in the Vivado block design, regenerate output products and bitstream, and export a fresh XSA with bitstream. Update/build the Vitis platform and launch with the matching hardware and ELF. Keep the ARM compiler flags and measurement boundaries fixed. FPGA area and WNS come from the newly routed build; UART gives the new board time. Full builds can exceed the rehearsal window. While it runs, show baseline evidence and label any new result by the stage that has actually finished. [GUI flow](gui_flow/README.md) · [Project build instructions](README.md)
5. **Explain the difference in one sentence.** For example: “I expected extra cycles because each bank needed two reads. The achieved II stayed at one; I’d check how many ports or copies HLS inferred before claiming the change slowed anything down.” Then point to the relevant report.

**Practice round without the answers visible**

- Draw one Sol 4 bank and label both addresses it reads for group 3, bank 5.
- Which exact index or stride would skip pixels if someone changed only the Sol 2 loop bound?
- At 100 MHz, convert 840 cycles to microseconds. Explain why the ARM reported 8.634 µs.
- Which timer interval changes when only the ARM packer changes? Which Vivado reports would you expect to match?
- How could two implementations both have 92% accuracy and still disagree on individual images? Which Q3 evidence answers that stronger question?
- Find the first weight width below the accuracy threshold. Why would the team choose eight bits even though seven passed?
- Point to one experiment where changing hardware improved throughput, and another where changing completion handling mainly reduced bus traffic.

**Answer check:** Group 3, bank 5 uses `W1r[neuron][6][5]` and `W1r[neuron][7][5]`. Halving the lanes while retaining a 16-pixel stride/shift drops eight contributions per group. 840 cycles is 8.40 µs; ARM completion includes start and polling overhead. Packing is `t1−t0`; software-only edits reuse the routed hardware. Equal correct counts need not refer to the same images; the Q3 runs matched the same golden digit on every image. Six-bit weights failed; eight bits stayed within one correct label of baseline and saved eight BRAM tiles. Sol 3 to Sol 4 illustrates compute speedup; Q3 interrupt versus polling illustrates the traffic trade-off.
