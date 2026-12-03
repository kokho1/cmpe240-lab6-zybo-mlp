#!/bin/bash
# CMPE 240 Lab 6 - quick C-simulation precision sweep of the given Solution 1 (mlp_top).
# One type family at a time; everything else at the original widths.
# Same sources and testbench as the Vitis HLS component (tb_precision.cpp, all 5000 images);
# g++ + Xilinx ap_fixed headers give bit-identical results to Vitis csim.
#
# Usage (Git Bash, from the lab6_q2 folder):   bash csim_sweep.sh
# Output: csim_sweep/results.csv  and  csim_sweep/logs/<point>.txt

cd "$(dirname "$0")"
INC="${XILINX_VITIS:?Load the Vitis environment first}/include"
OUT=csim_sweep
mkdir -p $OUT/logs $OUT/run
cp src/x_test.dat src/y_test.dat $OUT/run/

POINTS=(
  "baseline|base|-|"
  # input_t <W,2>   (pixel is 0 or 1, needs 2 integer bits to hold +1.0)
  "input_8|input|<8,2>|-DIN_W=8 -DIN_I=2"
  "input_4|input|<4,2>|-DIN_W=4 -DIN_I=2"
  "input_3|input|<3,2>|-DIN_W=3 -DIN_I=2"
  "input_2|input|<2,2>|-DIN_W=2 -DIN_I=2"
  "input_16_1|input|<16,1>|-DIN_W=16 -DIN_I=1"
  # w1_t <W,2>, w2_t <W,3>  (weights and biases)
  "weight_12|weight|<12,2>/<12,3>|-DW1_W=12 -DW2_W=12"
  "weight_10|weight|<10,2>/<10,3>|-DW1_W=10 -DW2_W=10"
  "weight_9|weight|<9,2>/<9,3>|-DW1_W=9 -DW2_W=9"
  "weight_8|weight|<8,2>/<8,3>|-DW1_W=8 -DW2_W=8"
  "weight_7|weight|<7,2>/<7,3>|-DW1_W=7 -DW2_W=7"
  "weight_6|weight|<6,2>/<6,3>|-DW1_W=6 -DW2_W=6"
  "weight_5|weight|<5,2>/<5,3>|-DW1_W=5 -DW2_W=5"
  # acc1_t <W,7>
  "acc_24|acc|<24,7>|-DACC_W=24 -DACC_I=7"
  "acc_20|acc|<20,7>|-DACC_W=20 -DACC_I=7"
  "acc_16|acc|<16,7>|-DACC_W=16 -DACC_I=7"
  "acc_14|acc|<14,7>|-DACC_W=14 -DACC_I=7"
  "acc_13|acc|<13,7>|-DACC_W=13 -DACC_I=7"
  "acc_12|acc|<12,7>|-DACC_W=12 -DACC_I=7"
  "acc_11|acc|<11,7>|-DACC_W=11 -DACC_I=7"
  "acc_10|acc|<10,7>|-DACC_W=10 -DACC_I=7"
  # NL_inp_arg_t / NL_out_arg_t <W,4>  (sigmoid input and output)
  "act_14|act|<14,4>|-DACT_W=14 -DACT_IN_W=14"
  "act_12|act|<12,4>|-DACT_W=12 -DACT_IN_W=12"
  "act_11|act|<11,4>|-DACT_W=11 -DACT_IN_W=11"
  "act_10|act|<10,4>|-DACT_W=10 -DACT_IN_W=10"
  "act_9|act|<9,4>|-DACT_W=9 -DACT_IN_W=9"
  "act_8|act|<8,4>|-DACT_W=8 -DACT_IN_W=8"
  "act_7|act|<7,4>|-DACT_W=7 -DACT_IN_W=7"
)

echo "point,family,type,flags,correct,accuracy,drop_vs_92.00,verdict" > $OUT/results.csv
for p in "${POINTS[@]}"; do
  IFS='|' read -r name fam typ flags <<< "$p"
  [[ "$name" == \#* ]] && continue
  echo "=== $name  ($flags)"
  g++ -O2 -w $flags -DSWEEP_REPORT_ONLY -I"$INC" -Isrc \
      src/tb_precision.cpp src/mlp1.cpp src/activation.cpp src/wrapper.cpp \
      -o $OUT/run/tb_$name.exe || { echo "compile failed: $name"; continue; }
  ( cd $OUT/run && ./tb_$name.exe > ../logs/$name.txt 2>&1 && mv preds_baseline.txt ../logs/preds_$name.txt )
  r=$(grep '^RESULT,' $OUT/logs/$name.txt)
  correct=$(echo "$r" | cut -d, -f4); acc=$(echo "$r" | cut -d, -f5)
  drop=$(awk -v a="$acc" 'BEGIN{printf "%.2f", 92.00-a}')
  verdict=$(awk -v d="$drop" 'BEGIN{print (d>1.0)?"FAIL":"PASS"}')
  echo "$name,$fam,\"$typ\",\"$flags\",$correct,$acc,$drop,$verdict" >> $OUT/results.csv
  echo "    $acc %   drop $drop   $verdict"
  rm -f $OUT/run/tb_$name.exe
done
echo; column -s, -t < $OUT/results.csv
