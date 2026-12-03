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



// 1. HARDWARE CONFIGURATION


// Address assigned in Vivado Address Editor
#define MLP_BASE 0x43C00000U

// Register addresses from the generated DDR driver
#define REG_CTRL XMLP_TOP_CTRL_ADDR_AP_CTRL
#define REG_IMG  XMLP_TOP_CTRL_ADDR_IMG_DATA
#define REG_PRED XMLP_TOP_CTRL_ADDR_PRED_R_DATA

#define GTIMER_CTRL 0xF8F00208U
#define THRESHOLD 128
#define NUM_WORDS 25

// Set to 0 later for the cache experiment
#define FLUSH_CACHE 0

// Image buffer in memory.
// Only the first 25 words contain image data.
// Extra space provides cache-line alignment.
static u32 image_ddr[32]
    __attribute__((aligned(64)));

static double timer_hz = COUNTS_PER_SECOND;



// 2. TIMER FUNCTIONS


void init_timer(void)
{
    // Enable the ARM global timer
    Xil_Out32(GTIMER_CTRL, 0);
    Xil_Out32(GTIMER_CTRL, 1);

    // Enable the CPU cycle counter
    u32 value = 5;

    asm volatile("mcr p15, 0, %0, c9, c12, 0"
                 :: "r"(value));

    value = 1U << 31;

    asm volatile("mcr p15, 0, %0, c9, c12, 1"
                 :: "r"(value));

    // Measure the actual global timer frequency
    XTime start, end;
    u32 cpu_start, cpu_end;

    asm volatile("mrc p15, 0, %0, c9, c13, 0"
                 : "=r"(cpu_start));

    XTime_GetTime(&start);

    for (volatile int i = 0; i < 2000000; i++) {
        // Wait for calibration
    }

    XTime_GetTime(&end);

    asm volatile("mrc p15, 0, %0, c9, c13, 0"
                 : "=r"(cpu_end));

    if (end == start) {
        timer_hz = 0;
        return;
    }

    double ratio = (double)(cpu_end - cpu_start)
                 / (double)(end - start);

    timer_hz = XPAR_CPU_CORE_CLOCK_FREQ_HZ / ratio;
}

// Convert timer ticks into microseconds
double to_us(u64 ticks)
{
    return ticks * 1000000.0 / timer_hz;
}



// 3. IMAGE PREPARATION


void prepare_image(int image_index)
{
    // Clear the previous image
    for (int w = 0; w < NUM_WORDS; w++) {
        image_ddr[w] = 0;
    }

    // Convert 784 grayscale pixels into binary bits
    for (int p = 0; p < 784; p++) {

        if (test_img[image_index][p] >= THRESHOLD) {

            int word = p / 32;
            int bit  = p % 32;

            image_ddr[word] |= (1U << bit);
        }
    }
}

// 4. DDR COMMUNICATION


void send_ddr_address(void)
{
    // Make sure the latest image is written to DDR.
    // HP0 does not automatically see dirty CPU cache data.
#if FLUSH_CACHE
    Xil_DCacheFlushRange(
        (UINTPTR)image_ddr,
        sizeof(image_ddr)
    );
#endif

    // Get the address of the image buffer
    u64 address = (UINTPTR)image_ddr;

    // Send the 64-bit address using two 32-bit registers
    Xil_Out32(MLP_BASE + REG_IMG,
              (u32)address);

    Xil_Out32(MLP_BASE + REG_IMG + 4,
              (u32)(address >> 32));
}


void run_mlp(void)
{
    // Start the neural network
    Xil_Out32(MLP_BASE + REG_CTRL, 0x01);

    // Wait until ap_done becomes 1
    while ((Xil_In32(MLP_BASE + REG_CTRL) & 0x02) == 0) {
        // Polling
    }
}


u32 read_prediction(void)
{
    // Read the predicted digit from the IP
    return Xil_In32(MLP_BASE + REG_PRED);
}



// 5. MAIN PROGRAM


int main(void)
{
    int correct = 0;
    int mismatches = 0;

    u64 total_pack = 0;
    u64 total_transfer = 0;
    u64 total_compute = 0;
    u64 total_read = 0;
    u64 total_time = 0;

    XTime t0, t1, t2, t3, t4;

    printf("\r\n=== MLP1 DDR Master ===\r\n");
    printf("Images: %d\r\n", N_IMG);
    printf("Cache flush: %d\r\n", FLUSH_CACHE);

    init_timer();

    if (timer_hz <= 0) {
        printf("ERROR: Timer not running\r\n");
        return 1;
    }

    printf("Timer frequency: %.3f MHz\r\n",
           timer_hz / 1000000.0);

    // Check that the MLP is ready
    if ((Xil_In32(MLP_BASE + REG_CTRL) & 0x04) == 0) {
        printf("ERROR: MLP is not idle\r\n");
        return 1;
    }

    // Test every image
    for (int i = 0; i < N_IMG; i++) {

        XTime_GetTime(&t0);

        // Step 1: Prepare image in DDR buffer
        prepare_image(i);
        XTime_GetTime(&t1);

        // Step 2: Flush cache and send address
        send_ddr_address();
        XTime_GetTime(&t2);

        // Step 3: Run neural network
        run_mlp();
        XTime_GetTime(&t3);

        // Step 4: Read predicted digit
        u32 pred = read_prediction();
        XTime_GetTime(&t4);

        // Step 5: Check classification accuracy
        if (pred == test_label[i]) {
            correct++;
        }

        // Compare against C simulation predictions
        if (HAVE_GOLDEN && pred != golden_pred[i]) {
            mismatches++;
        }

        // Step 6: Save timing measurements
        total_pack     += t1 - t0;
        total_transfer += t2 - t1;
        total_compute  += t3 - t2;
        total_read     += t4 - t3;
        total_time     += t4 - t0;

        // Display the first five predictions
        if (i < 5) {
            printf("Image %d: Expected %d, Predicted %u\r\n",
                   i, test_label[i], (unsigned)pred);
        }
    }


  
    // 6. PRINT FINAL RESULTS
  

    printf("\r\n=== DDR RESULTS ===\r\n");

    printf("Images tested: %d\r\n", N_IMG);

    printf("Correct: %d\r\n", correct);

    printf("Accuracy: %.2f%%\r\n",
           100.0 * correct / N_IMG);

    if (HAVE_GOLDEN) {
        printf("Golden mismatches: %d\r\n", mismatches);
    }

    printf("Average packing: %.3f us\r\n",
           to_us(total_pack) / N_IMG);

    printf("Average DDR setup: %.3f us\r\n",
           to_us(total_transfer) / N_IMG);

    printf("Average compute: %.3f us\r\n",
           to_us(total_compute) / N_IMG);

    printf("Average read: %.3f us\r\n",
           to_us(total_read) / N_IMG);

    printf("Average total: %.3f us\r\n",
           to_us(total_time) / N_IMG);

    printf("Throughput: %.2f images/s\r\n",
           N_IMG * 1000000.0 / to_us(total_time));

    printf("=== DONE ===\r\n");

    return 0;
}