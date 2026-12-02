#include "mlp.h"
#include "weights3.h"

static const Poly_coeff_t coeff[2][3] = {
    { 0.50548498, 0.25716315, -0.03532942 },
    { 0, 0, 0 }
};

void mlp_core(ap_uint<800> bits, out_t a2[N_OUT])
{
#pragma HLS ARRAY_PARTITION variable=W1r complete dim=3
#pragma HLS BIND_STORAGE variable=W1r type=rom_2p impl=bram
#pragma HLS ARRAY_PARTITION variable=W2r complete dim=3

    // Layer 2 reads one row of five hidden outputs at a time.
    hid_t a1[5][5];
#pragma HLS ARRAY_PARTITION variable=a1 complete dim=2

    acc1_t acc1 = 0;
    ap_uint<800> sh = 0;
    int n = 0;
    int g = 0;
    int row = 0;
    int col = 0;

    L1_ALL: for (int s = 0; s < N_HID * 14; s++) {
#pragma HLS PIPELINE II=1

        ap_uint<800> cur = (g == 0) ? bits : sh;
        ap_uint<56> chunk = cur.range(55, 0);
        sh = cur >> 56;

        acc1_t psum = 0;
        L1_PAR: for (int k = 0; k < 56; k++) {
#pragma HLS UNROLL
            input_t xk = chunk[k] ? input_t(1.0) : input_t(0.0);
            // Each of the 28 banks supplies two weights, one from each group.
            psum += W1r[n][2 * g + k / 28][k % 28] * xk;
        }

        acc1_t base = (g == 0) ? (acc1_t)b1[n] : acc1;
        acc1 = base + psum;

        if (g == 13) {
            acc1_t z = acc1;
            if (z > 7) z = 7;
            else if (z < -8) z = -8;
            NL_out_arg_t out;
            Activation(SIGMOID, coeff, z, &out);
            a1[row][col] = out;
            if (col == 4) {
                col = 0;
                row++;
            } else {
                col++;
            }
            g = 0;
            n++;
        } else {
            g++;
        }
    }

    acc1_t acc2 = 0;
    int o = 0;
    int h = 0;

    L2_ALL: for (int s = 0; s < N_OUT * 5; s++) {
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
            Activation(SIGMOID, coeff, z, &out);
            a2[o] = out;
            h = 0;
            o++;
        } else {
            h++;
        }
    }
}
