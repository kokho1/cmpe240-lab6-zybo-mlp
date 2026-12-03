// CMPE 240 Lab 6 - ARM bare-metal app for the MLP IP (same app for every design point)
//
// For each image:
//   1. binarize + pack 784 pixels into 25 words (pixel p -> word p/32, bit p%32)
//   2. write the 25 words to the IP over AXI-Lite (M_AXI_GP0)
//   3. write ap_start, poll until ap_done
//   4. read the predicted digit
//
// Timing (XTime_GetTime, global timer = CPU clock / 2):
//   t0 ... pack ... t1 ... 25 writes ... t2 ... ap_start + poll ap_done ... t3 ... read pred ... t4
//   compute time = t3 - t2   (ap_start write -> ap_done seen by polling)
//   total time   = t4 - t0   (pack + 25 writes + start/poll + read pred)
// Register map comes from the HLS driver header (xmlp_top_hw.h), same for every solution.

#include <stdio.h>
#include "xil_io.h"
#include "xil_types.h"
#include "xparameters.h"   // XPAR_CPU_CORE_CLOCK_FREQ_HZ
// Vitis 2025.x (SDT flow): XTime/XTime_GetTime/COUNTS_PER_SECOND moved to xiltimer.h
#if __has_include("xtime_l.h")
#include "xtime_l.h"
#else
#include "xiltimer.h"
#endif
#include "test_data.h"

// Base address set in vivado/build_hw.tcl (assign_bd_address -offset 0x43C00000)
#define MLP_BASE        0x43C00000U

#define REG_CTRL        0x00    // bit0 ap_start, bit1 ap_done (clear on read), bit2 ap_idle
#define REG_PRED        0x10
#define REG_IMG_BASE    0x80    // 25 words: 0x80, 0x84, ... 0xE0

#define GTIMER_CTRL     0xF8F00208U   // Cortex-A9 global timer control register
#define THRESH          128     // same binarization threshold as the C testbench

#ifndef COUNTS_PER_SECOND
#error "COUNTS_PER_SECOND not defined by xtime_l.h - see README, Problems section"
#endif

// ---- clock check (temporary) -------------------------------------------------
// 1 = run a timer calibration at start-up: global timer vs CPU cycle counter, plus a
//     (the global-timer calibration below always runs).
#define CLOCK_CHECK 0   // 1 = also print compute time in CPU cycles for the first 5 images

// Cortex-A9 PMU cycle counter (PMCCNTR): counts CPU clock cycles (666.67 MHz on the Zybo)
static inline void ccnt_start(void)
{
    u32 v = (1U << 0) | (1U << 2);                         // PMCR: E=1 enable, C=1 reset CCNT
    __asm__ volatile("mcr p15, 0, %0, c9, c12, 0" :: "r"(v));
    v = 1U << 31;                                          // PMCNTENSET: enable CCNT
    __asm__ volatile("mcr p15, 0, %0, c9, c12, 1" :: "r"(v));
}
static inline u32 ccnt_read(void)
{
    u32 v;
    __asm__ volatile("mrc p15, 0, %0, c9, c13, 0" : "=r"(v));
    return v;
}

// Global-timer rate actually measured at start-up (ticks per second), see main()
static double timer_hz = (double)COUNTS_PER_SECOND;

static double ticks_to_us(u64 t)
{
    return (double)t * 1.0e6 / timer_hz;
}

int main(void)
{
    u32 words[25];
    int correct = 0, match_golden = 0, mismatches = 0;
    u64 sum_pack = 0, sum_write = 0, sum_compute = 0, sum_read = 0, sum_total = 0;
    u64 min_compute = ~0ULL, max_compute = 0;
    XTime t0, t1, t2, t3, t4, ta, tb;

    printf("\r\n=== CMPE 240 Lab 6: MLP on Zybo Z7-10 ===\r\n");
    printf("Images: %d, threshold: %d, BSP timer: %u counts/s\r\n",
           N_IMG, THRESH, (unsigned)COUNTS_PER_SECOND);

    // Start the Cortex-A9 global timer (base 0xF8F00200, control reg at +0x08, bit 0 = enable).
    // In Vitis 2025.x (xiltimer) XTime_GetTime() only reads the counter; the timer is started
    // only by the first sleep()/usleep() call. With JTAG boot (no FSBL) it would stay at 0.
    printf("Global timer CTRL before init = 0x%08x\r\n", (unsigned)Xil_In32(GTIMER_CTRL));
    Xil_Out32(GTIMER_CTRL, 0x0);       // stop
    Xil_Out32(GTIMER_CTRL, 0x1);       // enable, prescaler 0 -> should count at CPU clock / 2
    XTime_GetTime(&ta);
    for (volatile int d = 0; d < 1000; d++) { }
    XTime_GetTime(&tb);
    if (tb == ta) {
        printf("ERROR: global timer is not counting - timing results would be 0\r\n");
        return 1;
    }

    // Calibrate the global timer against the CPU cycle counter (PMCCNTR, CPU clock).
    // On this board/BSP the timer was found to tick at CPU/8 instead of CPU/2, so the
    // rate is measured here instead of trusting COUNTS_PER_SECOND.
    {
        XTime g0, g1;
        ccnt_start();
        u32 c0 = ccnt_read();
        XTime_GetTime(&g0);
        for (volatile int d = 0; d < 2000000; d++) { }
        XTime_GetTime(&g1);
        u32 c1 = ccnt_read();
        double ratio = (double)(c1 - c0) / (double)(g1 - g0);     // CPU cycles per tick
        timer_hz = (double)XPAR_CPU_CORE_CLOCK_FREQ_HZ / ratio;
        printf("Timer calibration: %lu CPU cycles / %llu ticks = %.3f CPU cycles per tick\r\n",
               (unsigned long)(c1 - c0), (unsigned long long)(g1 - g0), ratio);
        printf("Global timer rate used: %.3f MHz (BSP assumes %.3f MHz)\r\n",
               timer_hz / 1e6, (double)COUNTS_PER_SECOND / 1e6);
    }

    // cost of one XTime_GetTime call, to state the measurement overhead
    XTime_GetTime(&ta);
    XTime_GetTime(&tb);
    printf("XTime_GetTime overhead: %llu ticks (%.3f us)\r\n",
           (unsigned long long)(tb - ta), ticks_to_us(tb - ta));

    // IP must be idle before the first start
    if ((Xil_In32(MLP_BASE + REG_CTRL) & 0x4) == 0) {
        printf("ERROR: IP not idle (CTRL = 0x%08x). Check bitstream/address.\r\n",
               (unsigned)Xil_In32(MLP_BASE + REG_CTRL));
        return 1;
    }

    for (int i = 0; i < N_IMG; i++) {
        XTime_GetTime(&t0);

        // 1. binarize and pack
        for (int w = 0; w < 25; w++) words[w] = 0;
        for (int p = 0; p < 784; p++) {
            if (test_img[i][p] >= THRESH) words[p >> 5] |= (1U << (p & 31));
        }
        XTime_GetTime(&t1);

        // 2. 25 AXI-Lite writes
        for (int w = 0; w < 25; w++) {
            Xil_Out32(MLP_BASE + REG_IMG_BASE + 4 * w, words[w]);
        }
        XTime_GetTime(&t2);

        // 3. start and poll for done
#if CLOCK_CHECK
        u32 cc0 = ccnt_read();
#endif
        Xil_Out32(MLP_BASE + REG_CTRL, 0x1);
        while ((Xil_In32(MLP_BASE + REG_CTRL) & 0x2) == 0) { }
        XTime_GetTime(&t3);
#if CLOCK_CHECK
        u32 cc_compute = ccnt_read() - cc0;
#endif

        // 4. read result
        u32 pred = Xil_In32(MLP_BASE + REG_PRED);
        XTime_GetTime(&t4);

        if ((int)pred == test_label[i]) correct++;
        if (!HAVE_GOLDEN || (int)pred == golden_pred[i]) match_golden++;
        else if (mismatches++ < 20) {   // print the first 20 mismatches only
            printf("  img %d: board %u, C sim %u\r\n", i, (unsigned)pred, golden_pred[i]);
        }

        u64 c = t3 - t2;
        sum_pack    += t1 - t0;
        sum_write   += t2 - t1;
        sum_compute += c;
        sum_read    += t4 - t3;
        sum_total   += t4 - t0;
        if (c < min_compute) min_compute = c;
        if (c > max_compute) max_compute = c;

#if CLOCK_CHECK
        if (i < 5) {
            printf("img %d: compute = %lu CPU cycles = %.2f us at 666.67 MHz\r\n",
                   i, (unsigned long)cc_compute, cc_compute / 666.666687);
        }
#endif
        if (i < 5) {
            printf("img %d: label %d pred %u  compute %.2f us  total %.2f us\r\n",
                   i, test_label[i], (unsigned)pred, ticks_to_us(c), ticks_to_us(t4 - t0));
        }
    }

    printf("\r\n--- Results over %d images ---\r\n", N_IMG);
    printf("Accuracy            : %d / %d = %.2f %%\r\n", correct, N_IMG, 100.0 * correct / N_IMG);
    if (HAVE_GOLDEN)
        printf("Match C simulation  : %d / %d\r\n", match_golden, N_IMG);
    printf("Avg pack (binarize) : %.3f us\r\n", ticks_to_us(sum_pack) / N_IMG);
    printf("Avg 25 AXI writes   : %.3f us\r\n", ticks_to_us(sum_write) / N_IMG);
    printf("Avg compute (start->done): %.3f us  (min %.3f, max %.3f)\r\n",
           ticks_to_us(sum_compute) / N_IMG, ticks_to_us(min_compute), ticks_to_us(max_compute));
    printf("Avg read pred       : %.3f us\r\n", ticks_to_us(sum_read) / N_IMG);
    printf("Avg total per image : %.3f us\r\n", ticks_to_us(sum_total) / N_IMG);
    printf("Throughput (total)  : %.1f images/s\r\n", N_IMG / (ticks_to_us(sum_total) * 1.0e-6));
    printf("=== done ===\r\n");
    return 0;
}
