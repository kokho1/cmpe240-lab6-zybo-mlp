// CMPE 240 Lab 6 - ARM program for the MLP IP (simple version)
//
// For each test image:
//   1. turn the 784 pixels into 784 bits, packed into 25 words
//   2. write the 25 words into the IP (img registers)
//   3. start the IP and wait until it is done
//   4. read the predicted digit and compare it with the label
// Prints the accuracy and the average time per image.

#include <stdio.h>
#include "xil_io.h"        // Xil_Out32, Xil_In32: write/read a 32-bit register
#include "xparameters.h"   // base addresses from the Vivado Address Editor
#include "xiltimer.h"      // XTime_GetTime, COUNTS_PER_SECOND
#include "test_data.h"     // test_img, test_label, N_IMG

// IP base address (0x43C00000, set in the Vivado Address Editor)
#define MLP_BASE   XPAR_MLP_TOP_0_BASEADDR

// Register offsets (from xmlp_top_hw.h)
#define REG_CTRL   0x00    // bit 0 = start, bit 1 = done
#define REG_PRED   0x10    // predicted digit
#define REG_IMG    0x80    // img[0] at 0x80, img[1] at 0x84, ... img[24] at 0xE0

#define THRESH     128     // pixel >= 128 -> 1, else 0 (same as the testbench)

// Cortex-A9 global timer control register. The timer does not start by itself when the
// program is loaded through JTAG, so main() starts it.
#define TIMER_CTRL 0xF8F00208

// timer ticks -> microseconds
double to_us(XTime ticks)
{
    return (double)ticks * 1000000.0 / COUNTS_PER_SECOND;
}

int main(void)
{
    unsigned int words[25];
    int correct = 0;
    XTime t0, t1, t2, t3, t4;
    XTime sum_write = 0, sum_compute = 0, sum_total = 0;

    Xil_Out32(TIMER_CTRL, 1);          // start the global timer

    printf("\r\n=== MLP on Zybo Z7-10 ===\r\n");

    for (int i = 0; i < N_IMG; i++) {
        XTime_GetTime(&t0);

        // 1. binarize and pack: word w holds pixels w*32 to w*32+31,
        //    pixel w*32+b goes into bit b of word w
        for (int w = 0; w < 25; w++) {
            unsigned int value = 0;
            unsigned int bit = 1;              // bit 0 has value 1
            for (int b = 0; b < 32; b++) {
                int p = w * 32 + b;            // pixel number, 0 to 783
                if (p < 784 && test_img[i][p] >= THRESH)
                    value = value + bit;       // turn bit b on
                bit = bit * 2;                 // next bit: 1, 2, 4, 8, ...
            }
            words[w] = value;
        }
        XTime_GetTime(&t1);

        // 2. send the image: 25 register writes
        for (int w = 0; w < 25; w++)
            Xil_Out32(MLP_BASE + REG_IMG + 4 * w, words[w]);
        XTime_GetTime(&t2);

        // 3. start the IP, then wait for done
        Xil_Out32(MLP_BASE + REG_CTRL, 1);
        while ((Xil_In32(MLP_BASE + REG_CTRL) & 0x2) == 0) {
            // polling: keep reading until bit 1 (done) is 1
        }
        XTime_GetTime(&t3);

        // 4. read the result
        unsigned int pred = Xil_In32(MLP_BASE + REG_PRED);
        XTime_GetTime(&t4);

        if (pred == test_label[i])
            correct++;

        sum_write   += t2 - t1;    // 25 AXI-Lite writes
        sum_compute += t3 - t2;    // start -> done
        sum_total   += t4 - t0;    // everything for one image

        if (i < 5)
            printf("img %d: label %d, pred %u\r\n", i, test_label[i], pred);
    }

    printf("\r\nImages tested : %d\r\n", N_IMG);
    printf("Correct       : %d\r\n", correct);
    printf("Accuracy      : %.2f %%\r\n", 100.0 * correct / N_IMG);
    printf("Avg writes    : %.3f us\r\n", to_us(sum_write) / N_IMG);
    printf("Avg compute   : %.3f us\r\n", to_us(sum_compute) / N_IMG);
    printf("Avg total     : %.3f us\r\n", to_us(sum_total) / N_IMG);
    printf("=== done ===\r\n");
    return 0;
}