#include "mlp.h"

// Top function seen by the ARM. Same for every design.
// img[25]: 784 pixel bits, pixel p = word p/32, bit p%32
// pred   : predicted digit 0..9
void mlp_top(ap_uint<32> img[25], ap_uint<32> *pred)
{
#pragma HLS INTERFACE s_axilite port=img    bundle=CTRL
#pragma HLS INTERFACE s_axilite port=pred   bundle=CTRL
#pragma HLS INTERFACE s_axilite port=return bundle=CTRL

    // copy the 25 words into one 800-bit value (bits 784..799 stay 0)
    ap_uint<800> bits = 0;
    UNPACK: for (int w = 0; w < 25; w++) {
        #pragma HLS PIPELINE II=1
        bits.range(32*w + 31, 32*w) = img[w];
    }

    out_t y[N_OUT];
    mlp_core(bits, y);

    // argmax: index of the largest output score = predicted digit
    ap_uint<4> best = 0;
    ARGMAX: for (int k = 1; k < N_OUT; k++) {
        if (y[k] > y[best]) best = k;
    }
    *pred = best;
}
