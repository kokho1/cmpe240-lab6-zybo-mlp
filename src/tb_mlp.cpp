#include "mlp.h"
#include <cstdlib>
#include <fstream>
#include <iostream>

int main(int argc, char **argv)
{
    int count = 5000;
    if (argc > 1) count = std::atoi(argv[1]);
    if (count < 1) return 1;

    std::ifstream images("x_test.dat");
    std::ifstream labels("y_test.dat");
    int correct = 0;

    for (int i = 0; i < count; i++) {
        ap_uint<32> img[25];
        for (int word = 0; word < 25; word++) img[word] = 0;
        for (int p = 0; p < N_IN; p++) {
            int pixel;
            if (!(images >> pixel)) {
                std::cerr << "Missing pixels for image " << i << '\n';
                return 1;
            }
            if (pixel >= THRESH) img[p / 32][p % 32] = 1;
        }

        int label;
        if (!(labels >> label)) {
            std::cerr << "Missing label for image " << i << '\n';
            return 1;
        }
        ap_uint<32> pred;
        mlp_top(img, &pred);
        if (pred == label) correct++;
    }

    float accuracy = (float)correct / count * 100.0;
    std::cout << "Images: " << count << "  Accuracy: " << accuracy << "%\n";
    return 0;
}
