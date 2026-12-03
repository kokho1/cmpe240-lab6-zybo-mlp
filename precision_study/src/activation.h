#pragma once

#include <cmath>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <cstdlib>
using namespace std;
#include "math.h"
#include "ap_fixed.h"

#define kNumActivationFunctions 2
#define POLY_ORDER 2
#define SIGMOID 0
#define TANH 1

#define NUM_SAMPLES 20

#define ZMIN_LOC -4
#define ZMAX_LOC 4

#define ZMIN -8
#define ZMAX 8



#ifndef COEF_W
#define COEF_W 16
#endif
#ifndef COEF_I
#define COEF_I 4
#endif
#ifndef ACT_IN_W
#define ACT_IN_W 16
#endif
#ifndef ACT_IN_I
#define ACT_IN_I 4
#endif
#ifndef ACT_W
#define ACT_W 16
#endif
#ifndef ACT_I
#define ACT_I 4
#endif

typedef ap_fixed<COEF_W,COEF_I>     Poly_coeff_t;
typedef ap_fixed<ACT_IN_W,ACT_IN_I> NL_inp_arg_t;
typedef ap_fixed<ACT_W,ACT_I>       NL_out_arg_t;


void Activation(
  unsigned int activation_mode,
  const Poly_coeff_t coeff[kNumActivationFunctions][POLY_ORDER+1],
  NL_inp_arg_t z,
  NL_out_arg_t *y
);

void tanh_reference(double z, double *y);
void sigmoid_reference(double z, double *y);
