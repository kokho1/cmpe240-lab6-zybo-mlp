#include <stdio.h>
#include <stdint.h>
#include "xil_io.h"
#include "xil_types.h"
#include "xparameters.h"
#if __has_include("xtime_l.h")
#include "xtime_l.h"
#else
#include "xiltimer.h"
#endif
#include "test_data.h"

#define MLP_BASE        ((u32)XPAR_MLP_TOP_0_BASEADDR)

#define REG_CTRL        0x00    // bit0 ap_start, bit1 ap_done (clear on read), bit2 ap_idle
#define REG_PRED        0x10
#define REG_IMG_BASE    0x80    // 25 words: 0x80, 0x84, ... 0xE0

#define GTIMER_CTRL     0xF8F00208U   // Cortex-A9 global timer control register
#define THRESH          128
#define IMAGE_PIXELS    784
#define IMAGE_WORDS     25
#define AP_START        0x1
#define AP_DONE         0x2
#define AP_IDLE         0x4

#ifndef COUNTS_PER_SECOND
#error "COUNTS_PER_SECOND not defined by xtime_l.h - see README, Problems section"
#endif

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

// The timer rate is measured once before processing the images.
static double timer_hz = (double)COUNTS_PER_SECOND;

static double ticks_to_us(u64 t)
{
    return (double)t * 1.0e6 / timer_hz;
}

int main(void)
{
    u32 words[IMAGE_WORDS];
    int correct = 0, reference_matches = 0, mismatches = 0;
    u64 sum_pack = 0, sum_write = 0, sum_compute = 0, sum_read = 0, sum_total = 0;
    u64 min_compute = UINT64_MAX, max_compute = 0;
    XTime start, packed, sent, done, end, timer_start, timer_end;

    printf("\r\n=== CMPE 240 Lab 6: MLP on Zybo Z7-10 ===\r\n");
    printf("Images: %d, threshold: %d, BSP timer: %u counts/s\r\n",
           N_IMG, THRESH, (unsigned)COUNTS_PER_SECOND);

    // Enable the global timer when starting from JTAG.
    printf("Global timer CTRL before init = 0x%08x\r\n", (unsigned)Xil_In32(GTIMER_CTRL));
    Xil_Out32(GTIMER_CTRL, 0x0);       // stop
    Xil_Out32(GTIMER_CTRL, 0x1);       // enable, prescaler 0 -> should count at CPU clock / 2
    XTime_GetTime(&timer_start);
    for (volatile int d = 0; d < 1000; d++) { }
    XTime_GetTime(&timer_end);
    if (timer_end == timer_start) {
        printf("ERROR: global timer is not counting - timing results would be 0\r\n");
        return 1;
    }

    // Compare elapsed CPU cycles with global timer ticks.
    {
        XTime tick_start, tick_end;
        ccnt_start();
        u32 cpu_start = ccnt_read();
        XTime_GetTime(&tick_start);
        for (volatile int d = 0; d < 2000000; d++) { }
        XTime_GetTime(&tick_end);
        u32 cpu_end = ccnt_read();
        double ratio = (double)(cpu_end - cpu_start) / (double)(tick_end - tick_start);     // CPU cycles per tick
        timer_hz = (double)XPAR_CPU_CORE_CLOCK_FREQ_HZ / ratio;
        printf("Timer calibration: %lu CPU cycles / %llu ticks = %.3f CPU cycles per tick\r\n",
               (unsigned long)(cpu_end - cpu_start), (unsigned long long)(tick_end - tick_start), ratio);
        printf("Global timer rate used: %.3f MHz (BSP assumes %.3f MHz)\r\n",
               timer_hz / 1e6, (double)COUNTS_PER_SECOND / 1e6);
    }

    // Two consecutive reads measure the timer overhead.
    XTime_GetTime(&timer_start);
    XTime_GetTime(&timer_end);
    printf("XTime_GetTime overhead: %llu ticks (%.3f us)\r\n",
           (unsigned long long)(timer_end - timer_start), ticks_to_us(timer_end - timer_start));

    // IP must be idle before the first start
    if ((Xil_In32(MLP_BASE + REG_CTRL) & AP_IDLE) == 0) {
        printf("ERROR: IP not idle (CTRL = 0x%08x). Check bitstream/address.\r\n",
               (unsigned)Xil_In32(MLP_BASE + REG_CTRL));
        return 1;
    }

    for (int i = 0; i < N_IMG; i++) {
        XTime_GetTime(&start);

        // Pack each group of 32 pixels into one AXI word.
        for (int w = 0; w < IMAGE_WORDS; w++) words[w] = 0;
        for (int p = 0; p < IMAGE_PIXELS; p++) {
            if (test_img[i][p] >= THRESH) words[p >> 5] |= (1U << (p & 31));
        }
        XTime_GetTime(&packed);

        for (int w = 0; w < IMAGE_WORDS; w++) {
            Xil_Out32(MLP_BASE + REG_IMG_BASE + 4 * w, words[w]);
        }
        XTime_GetTime(&sent);

#if CLOCK_CHECK
        u32 cc0 = ccnt_read();
#endif
        Xil_Out32(MLP_BASE + REG_CTRL, AP_START);
        while ((Xil_In32(MLP_BASE + REG_CTRL) & AP_DONE) == 0) { }
        XTime_GetTime(&done);
#if CLOCK_CHECK
        u32 cc_compute = ccnt_read() - cc0;
#endif

        u32 pred = Xil_In32(MLP_BASE + REG_PRED);
        XTime_GetTime(&end);

        if ((int)pred == test_label[i]) correct++;
        if (!HAVE_GOLDEN || (int)pred == golden_pred[i]) reference_matches++;
        else if (mismatches++ < 20) {   // print the first 20 mismatches only
            printf("  img %d: board %u, C sim %u\r\n", i, (unsigned)pred, golden_pred[i]);
        }

        u64 compute_ticks = done - sent;
        sum_pack    += packed - start;
        sum_write   += sent - packed;
        sum_compute += compute_ticks;
        sum_read    += end - done;
        sum_total   += end - start;
        if (compute_ticks < min_compute) min_compute = compute_ticks;
        if (compute_ticks > max_compute) max_compute = compute_ticks;

#if CLOCK_CHECK
        if (i < 5) {
            printf("img %d: compute = %lu CPU cycles = %.2f us at 666.67 MHz\r\n",
                   i, (unsigned long)cc_compute, cc_compute / 666.666687);
        }
#endif
        if (i < 5) {
            printf("img %d: label %d pred %u  compute %.2f us  total %.2f us\r\n",
                   i, test_label[i], (unsigned)pred, ticks_to_us(compute_ticks), ticks_to_us(end - start));
        }
    }

    printf("\r\n--- Results over %d images ---\r\n", N_IMG);
    printf("Accuracy            : %d / %d = %.2f %%\r\n", correct, N_IMG, 100.0 * correct / N_IMG);
    if (HAVE_GOLDEN)
        printf("Match C simulation  : %d / %d\r\n", reference_matches, N_IMG);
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
