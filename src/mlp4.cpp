#include "mlp.h"
#include "weights3.h"

static const Poly_coeff_t coeff[2][3] = {
    { 0.50548498, 0.25716315, -0.03532942 },
    { 0, 0, 0 }
};

void mlp_core(ap_uint<800> bits, out_t scores[N_OUT])
{
#pragma HLS ARRAY_PARTITION variable=W1r complete dim=3
#pragma HLS BIND_STORAGE variable=W1r type=rom_2p impl=bram
#pragma HLS ARRAY_PARTITION variable=W2r complete dim=3

    // Layer 2 reads one row of five hidden outputs at a time.
    hid_t hidden[5][5];
#pragma HLS ARRAY_PARTITION variable=hidden complete dim=2

    acc1_t hidden_sum = 0;
    ap_uint<800> remaining = 0;
    int neuron = 0;
    int group = 0;
    int row = 0;
    int col = 0;

    L1_ALL: for (int step = 0; step < N_HID * 14; step++) {
#pragma HLS PIPELINE II=1

        ap_uint<800> pixels = (group == 0) ? bits : remaining;
        ap_uint<56> group_bits = pixels.range(55, 0);
        remaining = pixels >> 56;

        acc1_t group_sum = 0;
        L1_PAR: for (int lane = 0; lane < 56; lane++) {
#pragma HLS UNROLL
            input_t pixel = group_bits[lane] ? input_t(1.0) : input_t(0.0);
            // Each of the 28 banks supplies two weights, one from each group.
            int weight_row = 2 * group + lane / 28;
            int bank = lane % 28;
            group_sum += W1r[neuron][weight_row][bank] * pixel;
        }

        if (group == 0) hidden_sum = b1[neuron];
        hidden_sum += group_sum;

        if (group == 13) {
            acc1_t z = hidden_sum;
            if (z > 7) z = 7;
            else if (z < -8) z = -8;
            NL_out_arg_t out;
            Activation(SIGMOID, coeff, z, &out);
            hidden[row][col] = out;
            if (col == 4) {
                col = 0;
                row++;
            } else {
                col++;
            }
            group = 0;
            neuron++;
        } else {
            group++;
        }
    }

    acc1_t output_sum = 0;
    int digit = 0;
    int hidden_group = 0;

    L2_ALL: for (int step = 0; step < N_OUT * 5; step++) {
#pragma HLS PIPELINE II=1
        acc1_t group_sum = 0;
        L2_PAR: for (int lane = 0; lane < 5; lane++) {
#pragma HLS UNROLL
            group_sum += W2r[digit][hidden_group][lane] * hidden[hidden_group][lane];
        }

        if (hidden_group == 0) output_sum = b2[digit];
        output_sum += group_sum;

        if (hidden_group == 4) {
            acc1_t z = output_sum;
            if (z > 7) z = 7;
            else if (z < -8) z = -8;
            NL_out_arg_t out;
            Activation(SIGMOID, coeff, z, &out);
            scores[digit] = out;
            hidden_group = 0;
            digit++;
        } else {
            hidden_group++;
        }
    }
}
