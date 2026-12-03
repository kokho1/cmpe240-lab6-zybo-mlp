// Time one image from pixel packing to the predicted digit.

#include <stdio.h>
#include "xil_io.h"
#include "xparameters.h"
#include "xiltimer.h"
#include "test_data.h"

#define MLP_BASE    XPAR_MLP_TOP_0_BASEADDR
#define CTRL        0x00    // bit 0 = ap_start, bit 1 = ap_done
#define PRED        0x10
#define IMG         0x80    // img[0] at 0x80, img[1] at 0x84, ... img[24] at 0xE0

#define THRESH      128

#define GTIMER_CTRL 0xF8F00208

#define UART_BASE   XPAR_XUARTPS_0_BASEADDR
#define UART_STATUS 0x2C
#define UART_FIFO   0x30
#define TX_EMPTY    0x08    // status bit 3: nothing left in the send FIFO
#define TX_FULL     0x10    // status bit 4: send FIFO is full
#define TX_ACTIVE   0x800   // status bit 11: a character is still being sent

#define N_CHARS     2000

void uart_wait_done(void)
{
    while ((Xil_In32(UART_BASE + UART_STATUS) & TX_EMPTY) == 0) { }
    while ((Xil_In32(UART_BASE + UART_STATUS) & TX_ACTIVE) != 0) { }
}

int main(void)
{
    unsigned int words[25];
    int correct = 0;
    XTime t0, t1, t2, t3, t4;
    double pack_sum = 0, write_sum = 0, compute_sum = 0, total_sum = 0;

    Xil_Out32(GTIMER_CTRL, 0);
    Xil_Out32(GTIMER_CTRL, 1);

    printf("\r\n=== MLP on Zybo Z7-10: %d images ===\r\n", N_IMG);

    // At 115200 baud with 8N1, each character takes ten bit times.
    uart_wait_done();
    XTime_GetTime(&t0);
    for (int c = 0; c < N_CHARS; c++) {
        while (Xil_In32(UART_BASE + UART_STATUS) & TX_FULL) { }
        Xil_Out32(UART_BASE + UART_FIFO, '\r');
    }
    uart_wait_done();
    XTime_GetTime(&t1);

    double uart_seconds = N_CHARS * 10.0 / 115200.0;
    double ticks_per_us = (double)(t1 - t0) / (uart_seconds * 1.0e6);
    printf("Timer speed: measured %.1f MHz, BSP assumes %.1f MHz\r\n",
           ticks_per_us, COUNTS_PER_SECOND / 1.0e6);

    for (int i = 0; i < N_IMG; i++) {
        XTime_GetTime(&t0);

        // Pixel p goes in word p / 32, bit p % 32.
        for (int w = 0; w < 25; w++) {
            unsigned int value = 0;
            unsigned int bit = 1;
            for (int b = 0; b < 32; b++) {
                int p = w * 32 + b;
                if (p < 784 && test_img[i][p] >= THRESH)
                    value = value + bit;
                bit = bit * 2;
            }
            words[w] = value;
        }
        XTime_GetTime(&t1);

        for (int w = 0; w < 25; w++)
            Xil_Out32(MLP_BASE + IMG + 4 * w, words[w]);
        XTime_GetTime(&t2);

        Xil_Out32(MLP_BASE + CTRL, 1);
        while ((Xil_In32(MLP_BASE + CTRL) & 2) == 0) {
        }
        XTime_GetTime(&t3);

        int pred = Xil_In32(MLP_BASE + PRED);
        XTime_GetTime(&t4);

        if (pred == test_label[i])  correct++;

        pack_sum    += (t1 - t0);
        write_sum   += (t2 - t1);
        compute_sum += (t3 - t2);
        total_sum   += (t4 - t0);

        if (i < 5)
            printf("img %d: label %d, pred %d\r\n", i, test_label[i], pred);
    }

    printf("\r\nAccuracy                            : %d / %d = %.2f %%\r\n", correct, N_IMG, 100.0 * correct / N_IMG);
    printf("Avg time taken by CPU to pack       : %.3f us\r\n", pack_sum    / ticks_per_us / N_IMG);
    printf("Avg time taken to write 25 words    : %.3f us\r\n", write_sum   / ticks_per_us / N_IMG);
    printf("Avg time taken by IP to compute     : %.3f us\r\n", compute_sum / ticks_per_us / N_IMG);
    printf("Avg total time taken                : %.3f us\r\n", total_sum   / ticks_per_us / N_IMG);
    printf("Throughput                          : %.1f images/s\r\n", N_IMG / (total_sum / ticks_per_us * 1.0e-6));
    printf("=== done ===\r\n");
    return 0;
}
