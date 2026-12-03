#pragma once
#ifndef MLP_H
#define MLP_H
#include "activation.h"
#include "ap_int.h"

#define N_IN  784
#define N_HID 25
#define N_OUT 10

#define THRESH 128                 // binarization threshold: pixel >= THRESH -> 1

// ---- Precision study: every width can be overridden with -D flags.
// ---- Defaults are the original Solution 1 widths (no flags = unchanged design).
#ifndef IN_W
#define IN_W 16
#endif
#ifndef IN_I
#define IN_I 2
#endif
#ifndef W1_W
#define W1_W 16
#endif
#ifndef W1_I
#define W1_I 2
#endif
#ifndef W2_W
#define W2_W 16
#endif
#ifndef W2_I
#define W2_I 3
#endif
#ifndef ACC_W
#define ACC_W 32
#endif
#ifndef ACC_I
#define ACC_I 7
#endif
#ifndef ACC2_W
#define ACC2_W 32
#endif
#ifndef ACC2_I
#define ACC2_I 5
#endif

typedef ap_fixed<IN_W,IN_I>     input_t;   // pixel value, now always 0.0 or 1.0
typedef ap_fixed<W1_W,W1_I>     w1_t;      // W1, b1   [-1.18, 0.94]
typedef ap_fixed<ACC_W,ACC_I>   acc1_t;    // z1       [-31.9, 21.0] + margin (mlp1.cpp uses it for BOTH layers)
typedef ap_fixed<W2_W,W2_I>     w2_t;      // W2, b2   [-2.28, 1.57]
typedef ap_fixed<ACC2_W,ACC2_I> acc2_t;    // z2       [-13.0, 8.3]  (declared, not used by mlp1.cpp)
typedef NL_out_arg_t    hid_t;     // a1 = sigmoid output
typedef NL_out_arg_t    out_t;     // a2 = sigmoid output
#include "weights.h"

void mlp_core(ap_uint<800> bits, out_t a2[N_OUT]);
void mlp_top(ap_uint<32> img[25], ap_uint<32> *pred);

#endif
