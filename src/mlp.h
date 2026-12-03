#pragma once
#ifndef MLP_H
#define MLP_H
#include "activation.h"
#include "ap_int.h"

#define N_IN  784
#define N_HID 25
#define N_OUT 10

#define THRESH 128                 // binarization threshold: pixel >= THRESH -> 1

typedef ap_fixed<16,2>  input_t;   // pixel value, now always 0.0 or 1.0
typedef ap_fixed<16,2>  w1_t;      // W1, b1   [-1.18, 0.94]
typedef ap_fixed<32,7>  acc1_t;    // z1       [-31.9, 21.0] + margin
typedef ap_fixed<16,3>  w2_t;      // W2, b2   [-2.28, 1.57]
typedef ap_fixed<32,5>  acc2_t;    // z2       [-13.0, 8.3]
typedef NL_out_arg_t    hid_t;     // a1 = sigmoid output
typedef NL_out_arg_t    out_t;     // a2 = sigmoid output
// Weights are included by each design file: mlp1.cpp and mlp2.cpp use weights.h, mlp3.cpp uses weights3.h

void mlp_core(ap_uint<800> bits, out_t a2[N_OUT]);
void mlp_top(ap_uint<32> img[25], ap_uint<32> *pred);

#endif
