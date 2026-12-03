#include "mlp.h"

static const Poly_coeff_t coeff[kNumActivationFunctions][POLY_ORDER + 1] = {
    { 0.50548498, 0.25716315, -0.03532942 },
    { 0, 0, 0 }
};

void mlp_core(ap_uint<800> bits, out_t scores[N_OUT])
{
  hid_t hidden[N_HID];

  NEURON: for (int neuron = 0; neuron < N_HID + N_OUT; neuron++) {
      acc1_t sum;

      if (neuron < N_HID) {
          sum = b1[neuron];
          L1_MAC: for (int input_index = 0; input_index < N_IN; input_index++) {
              #pragma HLS PIPELINE II=1
              input_t pixel = bits[input_index] ? input_t(1.0) : input_t(0.0);
              sum += W1[neuron][input_index] * pixel;
          }
      } else {
          int digit = neuron - N_HID;
          sum = b2[digit];
          L2_MAC: for (int j = 0; j < N_HID; j++) {
              #pragma HLS PIPELINE II=1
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
