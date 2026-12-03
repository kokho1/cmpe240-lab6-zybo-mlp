#include "mlp.h"
#include "weights3.h"   // W1r[25][28][28], W2r[10][5][5] (regrouped as [neuron][group][lane]) and biases b1, b2

// Solution 3 - one pipelined loop per layer, 28 lanes in Layer 1, 5 lanes in Layer 2.
//
// Layer 1: 25 neurons x 28 groups = 700 steps. Each step adds 28 pixels.
// Layer 2: 10 neurons x 5 groups  = 50 steps.  Each step adds 5 hidden values.
// Counters (n, g) and (o, h) track neuron and group, so no division is needed.
//
// Why W1r / W2r / a1[5][5]: with "cyclic factor=28" or "factor=5" (not powers of 2),
// HLS built a divider per lane to find the address: (g*28+k)/28 and (h*5+m)/5.
// That cost 96 + 16 extra DSPs. With 3D arrays and "complete" on the lane dimension,
// lane k always reads bank k at a simple address, so no divider is needed.

// Sigmoid polynomial coefficients (constants, so no AXI port is needed)
static const Poly_coeff_t coeff[2][3] = {
    { 0.50548498, 0.25716315, -0.03532942 },
    { 0, 0, 0 }
};

void mlp_core(ap_uint<800> bits, out_t a2[10])
{
#pragma HLS ARRAY_PARTITION variable=W1r complete dim=3
#pragma HLS ARRAY_PARTITION variable=W2r complete dim=3

    hid_t a1[5][5];          // 25 hidden outputs, stored as [group][lane] for Layer 2
#pragma HLS ARRAY_PARTITION variable=a1 complete dim=2

    // ---------------- Layer 1: 784 -> 25 ----------------
    acc1_t acc1 = 0;
    ap_uint<800> sh = 0;
    int n = 0;      // neuron  0..24
    int g = 0;      // group   0..27 (28 pixels per group)
    int ar = 0;     // a1 row    0..4  (where neuron n is stored: a1[ar][ac])
    int ac = 0;     // a1 column 0..4

    L1_ALL: for (int s = 0; s < 25 * 28; s++) {
#pragma HLS PIPELINE II=1
        // new neuron: start again from pixel 0
        ap_uint<800> cur = (g == 0) ? bits : sh;
        ap_uint<28> chunk = cur.range(27, 0);
        sh = cur >> 28;

        // 28 lanes: pixel is 0 or 1, so each lane adds the weight or 0
        acc1_t psum = 0;
        L1_PAR: for (int k = 0; k < 28; k++) {
#pragma HLS UNROLL
            input_t xk = chunk[k] ? input_t(1.0) : input_t(0.0);
            psum += W1r[n][g][k] * xk;
        }

        // new neuron: start from the bias
        acc1_t base = (g == 0) ? (acc1_t)b1[n] : acc1;
        acc1 = base + psum;

        // last group: clamp, sigmoid, store, move to the next neuron
        if (g == 27) {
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

    // ---------------- Layer 2: 25 -> 10 ----------------
    acc1_t acc2 = 0;
    int o = 0;      // output neuron 0..9
    int h = 0;      // group         0..4 (5 hidden values per group)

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
