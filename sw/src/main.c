#include <stdio.h>
#include "xil_io.h"
#include "xparameters.h"
#include "xiltimer.h"
#include "test_data.h"

#define MLP_BASE XPAR_MLP_TOP_0_BASEADDR
#define REG_CTRL 0x00
#define REG_PRED 0x10
#define REG_IMG  0x80
#define AP_START 0x01
#define AP_DONE  0x02
#define THRESH   128
#define IMAGE_PIXELS 784
#define WORD_BITS 32
#define IMAGE_WORDS 25
#define TIMER_CTRL 0xF8F00208

double to_us(XTime ticks)
{
    return (double)ticks * 1000000.0 / COUNTS_PER_SECOND;
}

int main(void)
{
    unsigned int words[IMAGE_WORDS];
    int correct = 0;
    XTime start, packed, image_sent, done, end;
    XTime sum_write = 0, sum_compute = 0, sum_total = 0;

    Xil_Out32(TIMER_CTRL, 1);
    printf("\r\n=== MLP on Zybo Z7-10 ===\r\n");

    for (int i = 0; i < N_IMG; i++) {
        XTime_GetTime(&start);

        for (int word = 0; word < IMAGE_WORDS; word++) {
            unsigned int packed_word = 0;
            unsigned int mask = 1;
            for (int bit = 0; bit < WORD_BITS; bit++) {
                int pixel = word * WORD_BITS + bit;
                if (pixel < IMAGE_PIXELS && test_img[i][pixel] >= THRESH) {
                    packed_word += mask;
                }
                mask *= 2;
            }
            words[word] = packed_word;
        }
        XTime_GetTime(&packed);

        for (int word = 0; word < IMAGE_WORDS; word++) {
            Xil_Out32(MLP_BASE + REG_IMG + 4 * word, words[word]);
        }
        XTime_GetTime(&image_sent);

        Xil_Out32(MLP_BASE + REG_CTRL, AP_START);
        while ((Xil_In32(MLP_BASE + REG_CTRL) & AP_DONE) == 0) {
            // Wait for ap_done.
        }
        XTime_GetTime(&done);

        unsigned int pred = Xil_In32(MLP_BASE + REG_PRED);
        XTime_GetTime(&end);

        if (pred == test_label[i])
            correct++;

        sum_write += image_sent - packed;
        sum_compute += done - image_sent;
        sum_total += end - start;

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
