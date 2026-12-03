#pragma once

#include "ap_fixed.h"

#define kNumActivationFunctions 2
#define POLY_ORDER 2
#define SIGMOID 0
#define TANH 1

#define ZMIN_LOC -4
#define ZMAX_LOC 4

typedef ap_fixed<16,4> Poly_coeff_t;
typedef ap_fixed<16,4> NL_inp_arg_t;
typedef ap_fixed<16,4> NL_out_arg_t;

void Activation(
  unsigned int activation_mode,
  const Poly_coeff_t coeff[kNumActivationFunctions][POLY_ORDER+1],
  NL_inp_arg_t z,
  NL_out_arg_t *y
);
