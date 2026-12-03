#include "mlp.h"

static const Poly_coeff_t coeff[kNumActivationFunctions][POLY_ORDER + 1] = {
    { 0.50548498, 0.25716315, -0.03532942 },
    { 0, 0, 0 }
};

void mlp_core(ap_uint<800> bits, out_t scores[N_OUT])
{
  #pragma HLS ARRAY_PARTITION variable=W1 cyclic factor=16 dim=2
  #pragma HLS ARRAY_PARTITION variable=W2 cyclic factor=5 dim=2

  hid_t hidden[N_HID];
  #pragma HLS ARRAY_PARTITION variable=hidden cyclic factor=5

  NEURON: for (int neuron = 0; neuron < N_HID + N_OUT; neuron++) {
      acc1_t sum;

      if (neuron < N_HID) {
          sum = b1[neuron];
          ap_uint<800> remaining = bits;
          L1_MAC: for (int first = 0; first < N_IN; first += 16) {
              #pragma HLS PIPELINE II=1
              ap_uint<16> group_bits = remaining.range(15, 0);
              remaining = remaining >> 16;
              acc1_t group_sum = 0;
              L1_PAR: for (int lane = 0; lane < 16; lane++) {
                  #pragma HLS UNROLL
                  input_t pixel = group_bits[lane] ? input_t(1.0) : input_t(0.0);
                  group_sum += W1[neuron][first + lane] * pixel;
              }
              sum += group_sum;
          }
      } else {
          int digit = neuron - N_HID;
          sum = b2[digit];
          L2_MAC: for (int j = 0; j < N_HID; j++) {
              #pragma HLS PIPELINE II=1
              #pragma HLS UNROLL factor=5
              sum += W2[digit][j] * hidden[j];
          }
      }

      if (sum > 7) sum = 7;
      else if (sum < -8) sum = -8;

      // One call here lets both layers share the sigmoid hardware.
      NL_out_arg_t out;
      Activation(SIGMOID, coeff, sum, &out);

      if (neuron < N_HID) hidden[neuron] = out;
      else scores[neuron - N_HID] = out;
  }
}
