// Layer 1 uses 56 input lanes. Layer 2 uses 5 output-layer input lane(s).
#include "mlp.h"

#include "weights3.h"   

static const Poly_coeff_t coeff[2][3] = {
    { 0.50548498, 0.25716315, -0.03532942 },
    { 0, 0, 0 }
};

void mlp_core(ap_uint<800> bits, out_t a2[10])
{
#pragma HLS ARRAY_PARTITION variable=W1r complete dim=3
#pragma HLS BIND_STORAGE variable=W1r type=rom_2p impl=bram
#pragma HLS ARRAY_PARTITION variable=W2r complete dim=3

    hid_t a1[5][5];          
#pragma HLS ARRAY_PARTITION variable=a1 complete dim=2

    acc1_t acc1 = 0;
    ap_uint<800> sh = 0;
    int n = 0;      
    int g = 0;      
    int ar = 0;     
    int ac = 0;     

    L1_ALL: for (int s = 0; s < 25 * 14; s++) {
#pragma HLS PIPELINE II=1
        
        ap_uint<800> cur = (g == 0) ? bits : sh;
        ap_uint<56> chunk = cur.range(55, 0);
        sh = cur >> 56;

        acc1_t psum = 0;
        L1_PAR: for (int k = 0; k < 56; k++) {
#pragma HLS UNROLL
            input_t xk = chunk[k] ? input_t(1.0) : input_t(0.0);
            psum += W1r[n][2*g + k/28][k%28] * xk;
        }

        acc1_t base = (g == 0) ? (acc1_t)b1[n] : acc1;
        acc1 = base + psum;

        if (g == 13) {
            acc1_t z = acc1;
            if (z > 7) z = 7;
            else if (z < -8) z = -8;
            NL_out_arg_t out;
            Activation(0, coeff, z, &out);
            a1[ar][ac] = out;
            if (ac == 4) { ac = 0; ar++; } else { ac++; }
            g = 0;
            n++;
        } else {
            g++;
        }
    }

    acc1_t acc2 = 0;
    int o = 0;      
    int h = 0;      

    L2_ALL: for (int s = 0; s < 10 * 5; s++) {
#pragma HLS PIPELINE II=1
        acc1_t psum = 0;
        L2_PAR: for (int m = 0; m < 5; m++) {
#pragma HLS UNROLL
            psum += W2r[o][h][m] * a1[h][m];
        }

        acc1_t base = (h == 0) ? (acc1_t)b2[o] : acc2;
        acc2 = base + psum;

        if (h == 4) {
            acc1_t z = acc2;
            if (z > 7) z = 7;
            else if (z < -8) z = -8;
            NL_out_arg_t out;
            Activation(0, coeff, z, &out);
            a2[o] = out;
            h = 0;
            o++;
        } else {
            h++;
        }
    }
}
