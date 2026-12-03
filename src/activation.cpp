#include "activation.h"

void Activation(unsigned int activation_mode,
                const Poly_coeff_t coeff[kNumActivationFunctions][POLY_ORDER + 1],
                NL_inp_arg_t z, NL_out_arg_t *y)
{
#pragma HLS ARRAY_PARTITION dim=0 type=complete variable=coeff
#pragma HLS PIPELINE II=1
    NL_inp_arg_t magnitude = (z < 0) ? NL_inp_arg_t(-z) : z;
    NL_out_arg_t x = magnitude;
    if (activation_mode == TANH) x = 2 * magnitude;

    // Keep the intermediate in fixed point before multiplying again.
    NL_out_arg_t slope = coeff[activation_mode][1] + coeff[activation_mode][2] * x;
    NL_out_arg_t result = coeff[activation_mode][0] + slope * x;
    if (z < 0) result = 1 - result;

    if (activation_mode == SIGMOID) {
        if (z > ZMAX_LOC) result = 1;
        else if (z < ZMIN_LOC) result = 0;
        *y = result;
    } else if (activation_mode == TANH) {
        if (z > ZMAX_LOC / 2) result = 1;
        else if (z < ZMIN_LOC / 2) result = 0;
        *y = 2 * result - 1;
    }
}
