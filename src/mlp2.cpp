#include "mlp.h"
#include "weights.h"     // W1, b1, W2, b2

// MLP2 (Solution 2)
// Layer 1: 16 lanes (16 multiplies per cycle), one neuron at a time
// Layer 2: 5 lanes
// One shared Activation

static const Poly_coeff_t coeff[kNumActivationFunctions][POLY_ORDER+1] = {
    { 0.50548498, 0.25716315, -0.03532942 },   // SIGMOID
    { 0, 0, 0 }                                // TANH (not used)
};

void mlp_core(ap_uint<800> bits, out_t a2[N_OUT])
{
  #pragma HLS ARRAY_PARTITION variable=W1 cyclic factor=16 dim=2
  #pragma HLS ARRAY_PARTITION variable=W2 cyclic factor=5  dim=2

  hid_t a1[N_HID];
  #pragma HLS ARRAY_PARTITION variable=a1 cyclic factor=5

  NEURON: for (int n = 0; n < N_HID + N_OUT; n++) {      // 35 neurons
      acc1_t acc;

      if (n < N_HID) {                                    // hidden neuron
          acc = b1[n];
          ap_uint<800> sh = bits;                         // fresh copy of the image for this neuron
          L1_MAC: for (int j = 0; j < N_IN; j += 16) {    // 49 iterations
              #pragma HLS PIPELINE II=1
              ap_uint<16> chunk = sh.range(15, 0);        // pixels j .. j+15
              sh = sh >> 16;                              // next 16 pixels move down
              acc1_t psum = 0;
              L1_PAR: for (int k = 0; k < 16; k++) {
                  #pragma HLS UNROLL
                  input_t xk = chunk[k] ? input_t(1.0) : input_t(0.0);
                  psum += W1[n][j+k] * xk;                // 16 multiplies, summed into psum
              }
              acc += psum;                                // only ONE add touches acc
          }
      }
      else {                                              // output neuron
          int k = n - N_HID;
          acc = b2[k];
          L2_MAC: for (int j = 0; j < N_HID; j++) {
              #pragma HLS PIPELINE II=1
              #pragma HLS UNROLL factor=5
              acc += W2[k][j] * a1[j];
          }
      }

      if (acc > 7) acc = 7;
      else if (acc < -8) acc = -8;

      NL_out_arg_t out;
      Activation(SIGMOID, coeff, acc, &out);              // the ONE call site

      if (n < N_HID) a1[n] = out;
      else           a2[n - N_HID] = out;
  }
}
