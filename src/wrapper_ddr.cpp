#include "mlp.h"

void mlp_top(ap_uint<32> img[25], ap_uint<32> *pred)
{
#pragma HLS INTERFACE m_axi port=img offset=slave bundle=gmem depth=25
#pragma HLS INTERFACE s_axilite port=img    bundle=CTRL
#pragma HLS INTERFACE s_axilite port=pred   bundle=CTRL
#pragma HLS INTERFACE s_axilite port=return bundle=CTRL

    ap_uint<800> bits = 0;
    UNPACK: for (int w = 0; w < 25; w++) {
        #pragma HLS PIPELINE II=1
        int first_bit = 32 * w;
        bits.range(first_bit + 31, first_bit) = img[w];
    }

    out_t scores[N_OUT];
    mlp_core(bits, scores);

    ap_uint<4> best = 0;
    ARGMAX: for (int digit = 1; digit < N_OUT; digit++) {
        if (scores[digit] > scores[best]) best = digit;
    }
    *pred = best;
}
