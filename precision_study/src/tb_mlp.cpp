#include "mlp.h"
#include <fstream>
#include <iostream>
#include <cstdlib>

// Number of test images: 5000 by default (C simulation),
// or the number given on the command line (co-simulation uses 20).
int main(int argc, char **argv)
{
    int n_test = 5000;
    if (argc > 1) n_test = atoi(argv[1]);

    std::ifstream ifx("x_test.dat");
    std::ifstream ify("y_test.dat");

    int correct = 0;

    for (int n = 0; n < n_test; n++) {
        // binarize and pack: pixel p -> word p/32, bit p%32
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
    }

    float accuracy = (float)correct / n_test * 100.0;
    std::cout << "Images: " << n_test << "  Accuracy: " << accuracy << "%" << std::endl;
    return 0;
}
