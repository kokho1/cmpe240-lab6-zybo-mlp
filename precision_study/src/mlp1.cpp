#include "mlp.h"

// MLP1
// 1 MAC for layer 1, 1 MAC for layer 2, one shared Activation

// Sigmoid coefficients (from sigmoid.dat), fixed inside the hardware
static const Poly_coeff_t coeff[kNumActivationFunctions][POLY_ORDER+1] = {
    { 0.50548498, 0.25716315, -0.03532942 },   // SIGMOID
    { 0, 0, 0 }                                // TANH (not used)
};

void mlp_core(ap_uint<800> bits, out_t a2[N_OUT])
{
  hid_t a1[N_HID];

  NEURON: for (int n = 0; n < N_HID + N_OUT; n++) {     // 25 hidden + 10 output
      acc1_t acc;

      if (n < N_HID) {                                   // hidden neuron
          acc = b1[n];
          L1_MAC: for (int j = 0; j < N_IN; j++) {
              #pragma HLS PIPELINE II=1
              input_t xj = bits[j] ? input_t(1.0) : input_t(0.0);
              acc += W1[n][j] * xj;
          }
      } else {                                           // output neuron
          int k = n - N_HID;
          acc = b2[k];
          L2_MAC: for (int j = 0; j < N_HID; j++) {
              #pragma HLS PIPELINE II=1
              acc += W2[k][j] * a1[j];
          }
      }

      if (acc > 7) acc = 7;
      else if (acc < -8) acc = -8;

      NL_out_arg_t out;
      Activation(SIGMOID, coeff, acc, &out);             // single call so one shared copy

      if (n < N_HID) a1[n] = out;
      else           a2[n - N_HID] = out;
  }
}
