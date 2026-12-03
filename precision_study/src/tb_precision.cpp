// Testbench for the precision study (Lab 6, solution 1)
// Same packing as tb_mlp.cpp: pixel >= 128 -> 1, pixel p goes to word p/32, bit p%32
// argv[1] = number of images (default 5000)
// Writes the predictions to preds_<TAG>.txt (used as golden file for the board)

#include "mlp.h"
#include <fstream>
#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <string>

#ifndef TAG
#define TAG "baseline"
#endif

int main(int argc, char **argv)
{
    int n_test = 5000;
    if (argc > 1) n_test = atoi(argv[1]);

    std::ifstream ifx("x_test.dat"), ify("y_test.dat");
    if (!ifx.is_open() || !ify.is_open()) {
        std::cout << "cannot open x_test.dat / y_test.dat" << std::endl;
        return 1;
    }
    std::ofstream fp((std::string("preds_") + TAG + ".txt").c_str());

    // print the widths used in this run
    printf("input_t  <%d,%d>\n", IN_W, IN_I);
    printf("w1_t     <%d,%d>\n", W1_W, W1_I);
    printf("w2_t     <%d,%d>\n", W2_W, W2_I);
    printf("acc1_t   <%d,%d>\n", ACC_W, ACC_I);
    printf("NL_inp   <%d,%d>\n", ACT_IN_W, ACT_IN_I);
    printf("NL_out   <%d,%d>\n", ACT_W, ACT_I);

    int correct = 0;
    for (int n = 0; n < n_test; n++) {
        ap_uint<32> img[25];
        for (int w = 0; w < 25; w++) img[w] = 0;
        for (int j = 0; j < N_IN; j++) {
            int pix;
            ifx >> pix;
            if (pix >= THRESH) img[j / 32][j % 32] = 1;
        }
        int label;
        ify >> label;

        ap_uint<32> pred;
        mlp_top(img, &pred);

        if ((int)pred == label) correct++;
        fp << (int)pred << "\n";
    }

    double acc = 100.0 * correct / n_test;
    printf("Accuracy: %d/%d = %.2f%%\n", correct, n_test, acc);
    printf("RESULT,%s,%d,%d,%.2f\n", TAG, n_test, correct, acc);

#ifdef SWEEP_REPORT_ONLY
    return 0;
#else
    if (acc >= 80.0) { std::cout << "PASS" << std::endl; return 0; }
    std::cout << "FAIL" << std::endl;
    return 1;
#endif
}
