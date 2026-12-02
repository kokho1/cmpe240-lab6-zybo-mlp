
#include "mlp.h"

void mlp_top(ap_uint<32> img[25], ap_uint<32> *pred)
{
    // NEW: Read image directly from DDR
    #pragma HLS INTERFACE m_axi port=img offset=slave bundle=gmem depth=25

    // Existing AXI-Lite control interface
    #pragma HLS INTERFACE s_axilite port=img bundle=CTRL
    #pragma HLS INTERFACE s_axilite port=pred bundle=CTRL
    #pragma HLS INTERFACE s_axilite port=return bundle=CTRL

    ap_uint<800> bits = 0;

    UNPACK: for (int w = 0; w < 25; w++) {
        #pragma HLS PIPELINE II=1
        bits.range(32*w + 31, 32*w) = img[w];
    }

    out_t y[N_OUT];

    mlp_core(bits, y);

    ap_uint<4> best = 0;

    ARGMAX: for (int k = 1; k < N_OUT; k++) {
        if (y[k] > y[best])
            best = k;
    }

    *pred = best;
}
