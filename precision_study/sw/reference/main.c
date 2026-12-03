
#include <stdio.h>
#include "xil_io.h"
#include "xil_types.h"
#include "xparameters.h"
#if __has_include("xtime_l.h")
#include "xtime_l.h"
#else
#include "xiltimer.h"
#endif
#include "test_data.h"

#define MLP_BASE        0x43C00000U

#define REG_CTRL        0x00
#define REG_PRED        0x10
#define REG_IMG_BASE    0x80

#define GTIMER_CTRL     0xF8F00208U
#define THRESH          128

#ifndef COUNTS_PER_SECOND
#error "COUNTS_PER_SECOND not defined by xtime_l.h - see README, Problems section"
#endif

#define CLOCK_CHECK 0

static inline void ccnt_start(void)
{
    u32 v = (1U << 0) | (1U << 2);
    __asm__ volatile("mcr p15, 0, %0, c9, c12, 0" :: "r"(v));
    v = 1U << 31;
    __asm__ volatile("mcr p15, 0, %0, c9, c12, 1" :: "r"(v));
}
static inline u32 ccnt_read(void)
{
    u32 v;
    __asm__ volatile("mrc p15, 0, %0, c9, c13, 0" : "=r"(v));
    return v;
}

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

    printf("Global timer CTRL before init = 0x%08x\r\n", (unsigned)Xil_In32(GTIMER_CTRL));
    Xil_Out32(GTIMER_CTRL, 0x0);
    Xil_Out32(GTIMER_CTRL, 0x1);
    XTime_GetTime(&ta);
    for (volatile int d = 0; d < 1000; d++) { }
    XTime_GetTime(&tb);
    if (tb == ta) {
        printf("ERROR: global timer is not counting - timing results would be 0\r\n");
        return 1;
    }

    {
        XTime g0, g1;
        ccnt_start();
        u32 c0 = ccnt_read();
        XTime_GetTime(&g0);
        for (volatile int d = 0; d < 2000000; d++) { }
        XTime_GetTime(&g1);
        u32 c1 = ccnt_read();
        double ratio = (double)(c1 - c0) / (double)(g1 - g0);
        timer_hz = (double)XPAR_CPU_CORE_CLOCK_FREQ_HZ / ratio;
        printf("Timer calibration: %lu CPU cycles / %llu ticks = %.3f CPU cycles per tick\r\n",
               (unsigned long)(c1 - c0), (unsigned long long)(g1 - g0), ratio);
        printf("Global timer rate used: %.3f MHz (BSP assumes %.3f MHz)\r\n",
               timer_hz / 1e6, (double)COUNTS_PER_SECOND / 1e6);
    }

    XTime_GetTime(&ta);
    XTime_GetTime(&tb);
    printf("XTime_GetTime overhead: %llu ticks (%.3f us)\r\n",
           (unsigned long long)(tb - ta), ticks_to_us(tb - ta));

    if ((Xil_In32(MLP_BASE + REG_CTRL) & 0x4) == 0) {
        printf("ERROR: IP not idle (CTRL = 0x%08x). Check bitstream/address.\r\n",
               (unsigned)Xil_In32(MLP_BASE + REG_CTRL));
        return 1;
    }

    for (int i = 0; i < N_IMG; i++) {
        XTime_GetTime(&t0);

        for (int w = 0; w < 25; w++) words[w] = 0;
        for (int p = 0; p < 784; p++) {
            if (test_img[i][p] >= THRESH) words[p >> 5] |= (1U << (p & 31));
        }
        XTime_GetTime(&t1);

        for (int w = 0; w < 25; w++) {
            Xil_Out32(MLP_BASE + REG_IMG_BASE + 4 * w, words[w]);
        }
        XTime_GetTime(&t2);

#if CLOCK_CHECK
        u32 cc0 = ccnt_read();
#endif
        Xil_Out32(MLP_BASE + REG_CTRL, 0x1);
        while ((Xil_In32(MLP_BASE + REG_CTRL) & 0x2) == 0) { }
        XTime_GetTime(&t3);
#if CLOCK_CHECK
        u32 cc_compute = ccnt_read() - cc0;
#endif

        u32 pred = Xil_In32(MLP_BASE + REG_PRED);
        XTime_GetTime(&t4);

        if ((int)pred == test_label[i]) correct++;
        if (!HAVE_GOLDEN || (int)pred == golden_pred[i]) match_golden++;
        else if (mismatches++ < 20) {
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
