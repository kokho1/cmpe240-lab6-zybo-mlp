// CMPE 240 Lab 6 - ARM program that runs the MLP IP on the Zybo Z7-10
//
// For each test image:
//   1. turn the 784 pixels into 784 bits (pixel >= 128 -> 1), packed into 25 words
//   2. write the 25 words into the IP's img registers (AXI-Lite, through M_AXI_GP0)
//   3. set ap_start, then wait until ap_done = 1
//   4. read the predicted digit from the pred register and compare it with the label
//
// Before that, the timer is checked against the UART (see step 0), so the times are correct
// even if the timer does not run at the speed the BSP assumes.

#include <stdio.h>
#include "xil_io.h"        // Xil_Out32 / Xil_In32: write / read a 32-bit register
#include "xparameters.h"   // base addresses
#include "xiltimer.h"      // XTime_GetTime, COUNTS_PER_SECOND
#include "test_data.h"     // test_img[][784], test_label[], N_IMG

// ---- MLP IP (base address from the Vivado Address Editor, offsets from xmlp_top_hw.h) ----
#define MLP_BASE    XPAR_MLP_TOP_0_BASEADDR   // 0x43C00000
#define CTRL        0x00    // bit 0 = ap_start, bit 1 = ap_done
#define PRED        0x10    // predicted digit
#define IMG         0x80    // img[0] at 0x80, img[1] at 0x84, ... img[24] at 0xE0

#define THRESH      128     // same threshold as the C testbench

// ---- Global timer (our stopwatch) ----
// With JTAG boot nobody starts it, so main() starts it (bit 0 = enable).
#define GTIMER_CTRL 0xF8F00208

// ---- UART1 (the serial port PuTTY reads), from xuartps_hw.h ----
#define UART_BASE   XPAR_XUARTPS_0_BASEADDR   // 0xE0001000
#define UART_STATUS 0x2C    // status register
#define UART_FIFO   0x30    // write a character here to send it
#define TX_EMPTY    0x08    // status bit 3: nothing left in the send FIFO
#define TX_FULL     0x10    // status bit 4: send FIFO is full
#define TX_ACTIVE   0x800   // status bit 11: a character is still being sent

#define N_CHARS     2000    // characters sent to check the timer

// wait until the UART has completely finished sending
void uart_wait_done(void)
{
    while ((Xil_In32(UART_BASE + UART_STATUS) & TX_EMPTY) == 0) { }
    while ((Xil_In32(UART_BASE + UART_STATUS) & TX_ACTIVE) != 0) { }
}

int main(void)
{
    unsigned int words[25];
    int correct = 0;        // board prediction == true label
    XTime t0, t1, t2, t3, t4;
    double pack_sum = 0, write_sum = 0, compute_sum = 0, total_sum = 0;   // in timer ticks

    Xil_Out32(GTIMER_CTRL, 0);   // stop the timer
    Xil_Out32(GTIMER_CTRL, 1);   // start it again, prescaler 0

    printf("\r\n=== MLP on Zybo Z7-10: %d images ===\r\n", N_IMG);

    // ---- 0. check the timer against the UART ----
    // The UART sends exactly 115200 bits per second (PuTTY shows readable text, so the speed is
    // right). One character = 10 bits (start + 8 data + stop), so N_CHARS characters take
    // N_CHARS * 10 / 115200 seconds. Counting timer ticks over that time gives the real timer speed.
    // '\r' (carriage return) is sent because it does not show anything on the screen.
    uart_wait_done();                        // let the line above finish first
    XTime_GetTime(&t0);
    for (int c = 0; c < N_CHARS; c++) {
        while (Xil_In32(UART_BASE + UART_STATUS) & TX_FULL) { }   // wait for space in the FIFO
        Xil_Out32(UART_BASE + UART_FIFO, '\r');
    }
    uart_wait_done();
    XTime_GetTime(&t1);

    double uart_seconds = N_CHARS * 10.0 / 115200.0;              // 0.1736 s
    double ticks_per_us = (double)(t1 - t0) / (uart_seconds * 1.0e6);
    printf("Timer speed: measured %.1f MHz, BSP assumes %.1f MHz\r\n",
           ticks_per_us, COUNTS_PER_SECOND / 1.0e6);

    // ---- run all test images ----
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

        // 2. send the image to the IP: 25 register writes
        for (int w = 0; w < 25; w++)
            Xil_Out32(MLP_BASE + IMG + 4 * w, words[w]);
        XTime_GetTime(&t2);

        // 3. start the IP and wait for done (bit 1 of CTRL)
        Xil_Out32(MLP_BASE + CTRL, 1);
        while ((Xil_In32(MLP_BASE + CTRL) & 2) == 0) {
            // wait
        }
        XTime_GetTime(&t3);

        // 4. read the result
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

    // ticks -> microseconds, using the MEASURED timer speed
    printf("\r\nAccuracy                            : %d / %d = %.2f %%\r\n", correct, N_IMG, 100.0 * correct / N_IMG);
    printf("Avg time taken by CPU to pack       : %.3f us\r\n", pack_sum    / ticks_per_us / N_IMG);
    printf("Avg time taken to write 25 words    : %.3f us\r\n", write_sum   / ticks_per_us / N_IMG);
    printf("Avg time taken by IP to compute     : %.3f us\r\n", compute_sum / ticks_per_us / N_IMG);
    printf("Avg total time taken                : %.3f us\r\n", total_sum   / ticks_per_us / N_IMG);
    printf("Throughput                          : %.1f images/s\r\n", N_IMG / (total_sum / ticks_per_us * 1.0e-6));
    printf("=== done ===\r\n");
    return 0;
}
