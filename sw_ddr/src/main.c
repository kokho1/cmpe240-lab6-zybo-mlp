#include <stdio.h>
#include "xil_io.h"
#include "xil_types.h"
#include "xil_cache.h"
#include "xparameters.h"

#if __has_include("xtime_l.h")
#include "xtime_l.h"
#else
#include "xiltimer.h"
#endif

#include "test_data.h"
#include "xmlp_top_hw.h"

#define MLP_BASE 0x43C00000U

#define REG_CTRL XMLP_TOP_CTRL_ADDR_AP_CTRL
#define REG_IMG  XMLP_TOP_CTRL_ADDR_IMG_DATA
#define REG_PRED XMLP_TOP_CTRL_ADDR_PRED_R_DATA

#define AP_START 0x01
#define AP_DONE  0x02
#define AP_IDLE  0x04

#define GTIMER_CTRL 0xF8F00208U
#define THRESHOLD 128
#define NUM_WORDS 25
#define IMAGE_PIXELS 784
#define WORD_BITS 32

#define FLUSH_CACHE 1  // Set to 0 for the stale-data experiment.

static u32 image_ddr[32] __attribute__((aligned(64)));

static double timer_hz = COUNTS_PER_SECOND;

void init_timer(void)
{
    Xil_Out32(GTIMER_CTRL, 0);
    Xil_Out32(GTIMER_CTRL, 1);

    // Use the Cortex-A9 cycle counter to calibrate the global timer.
    u32 counter_control = 5;  // Enable counting and reset the cycle counter.
    asm volatile("mcr p15, 0, %0, c9, c12, 0" :: "r"(counter_control));

    counter_control = 1U << 31;  // Bit 31 enables the cycle counter.
    asm volatile("mcr p15, 0, %0, c9, c12, 1" :: "r"(counter_control));

    XTime start, end;
    u32 cpu_start, cpu_end;

    asm volatile("mrc p15, 0, %0, c9, c13, 0" : "=r"(cpu_start));

    XTime_GetTime(&start);

    for (volatile int i = 0; i < 2000000; i++) {
    }

    XTime_GetTime(&end);

    asm volatile("mrc p15, 0, %0, c9, c13, 0" : "=r"(cpu_end));

    if (end == start) {
        timer_hz = 0;
        return;
    }

    double ratio = (double)(cpu_end - cpu_start) / (double)(end - start);

    timer_hz = XPAR_CPU_CORE_CLOCK_FREQ_HZ / ratio;
}

double to_us(u64 ticks)
{
    return ticks * 1000000.0 / timer_hz;
}

void prepare_image(int image_index)
{
    for (int w = 0; w < NUM_WORDS; w++) {
        image_ddr[w] = 0;
    }

    for (int pixel = 0; pixel < IMAGE_PIXELS; pixel++) {
        if (test_img[image_index][pixel] >= THRESHOLD) {
            int word = pixel / WORD_BITS;
            int bit = pixel % WORD_BITS;
            image_ddr[word] |= 1U << bit;
        }
    }
}

void send_ddr_address(void)
{
    // HP0 reads the buffer from DDR, so write back the ARM cache first.
#if FLUSH_CACHE
    Xil_DCacheFlushRange((UINTPTR)image_ddr, sizeof(image_ddr));
#endif

    u64 address = (UINTPTR)image_ddr;
    Xil_Out32(MLP_BASE + REG_IMG, (u32)address);
    Xil_Out32(MLP_BASE + REG_IMG + 4, (u32)(address >> 32));
}

void run_mlp(void)
{
    Xil_Out32(MLP_BASE + REG_CTRL, AP_START);

    while ((Xil_In32(MLP_BASE + REG_CTRL) & AP_DONE) == 0) {
        // Wait for ap_done.
    }
}

u32 read_prediction(void)
{
    return Xil_In32(MLP_BASE + REG_PRED);
}

int main(void)
{
    int correct = 0;
    int mismatches = 0;

    u64 total_pack = 0;
    u64 total_transfer = 0;
    u64 total_compute = 0;
    u64 total_read = 0;
    u64 total_time = 0;

    XTime start, packed, address_sent, done, end;

    printf("\r\n=== MLP1 DDR Master ===\r\n");
    printf("Images: %d\r\n", N_IMG);
    printf("Cache flush: %d\r\n", FLUSH_CACHE);

    init_timer();

    if (timer_hz <= 0) {
        printf("ERROR: Timer not running\r\n");
        return 1;
    }

    printf("Timer frequency: %.3f MHz\r\n", timer_hz / 1000000.0);

    if ((Xil_In32(MLP_BASE + REG_CTRL) & AP_IDLE) == 0) {
        printf("ERROR: MLP is not idle\r\n");
        return 1;
    }

    for (int i = 0; i < N_IMG; i++) {
        XTime_GetTime(&start);

        prepare_image(i);
        XTime_GetTime(&packed);

        send_ddr_address();
        XTime_GetTime(&address_sent);

        run_mlp();
        XTime_GetTime(&done);

        u32 pred = read_prediction();
        XTime_GetTime(&end);

        if (pred == test_label[i]) {
            correct++;
        }

        if (HAVE_GOLDEN && pred != golden_pred[i]) {
            mismatches++;
        }

        total_pack += packed - start;
        total_transfer += address_sent - packed;
        total_compute += done - address_sent;
        total_read += end - done;
        total_time += end - start;

        if (i < 5) {
            printf("Image %d: Expected %d, Predicted %u\r\n", i, test_label[i], (unsigned)pred);
        }
    }

    printf("\r\n=== DDR RESULTS ===\r\n");
    printf("Images tested: %d\r\n", N_IMG);
    printf("Correct: %d\r\n", correct);
    printf("Accuracy: %.2f%%\r\n", 100.0 * correct / N_IMG);

    if (HAVE_GOLDEN) {
        printf("Golden mismatches: %d\r\n", mismatches);
    }

    printf("Average packing: %.3f us\r\n", to_us(total_pack) / N_IMG);
    printf("Average DDR setup: %.3f us\r\n", to_us(total_transfer) / N_IMG);
    printf("Average compute: %.3f us\r\n", to_us(total_compute) / N_IMG);
    printf("Average read: %.3f us\r\n", to_us(total_read) / N_IMG);
    printf("Average total: %.3f us\r\n", to_us(total_time) / N_IMG);
    printf("Throughput: %.2f images/s\r\n", N_IMG * 1000000.0 / to_us(total_time));
    printf("=== DONE ===\r\n");

    return 0;
}
