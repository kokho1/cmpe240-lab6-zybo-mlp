
set root [file normalize [file join [file dirname [info script]] ..]]
set name [lindex $argv 0]
set run  [file join $root runs $name]
set n    5000

proc nums {f} { set h [open $f]; set d [read $h]; close $h; return [regexp -all -inline {\d+} $d] }
proc rows {l w} {
    set out {}
    for {set i 0} {$i < [llength $l]} {incr i $w} { lappend out [join [lrange $l $i [expr {$i+$w-1}]] ,], }
    return [join $out \n]
}

set pix  [nums $root/src/x_test.dat]
set lab  [lrange [nums $root/src/y_test.dat] 0 [expr {$n-1}]]
set pf   $run/hls/hls/csim/build/preds_baseline.txt
set have [file exists $pf]
set gold [expr {$have ? [lrange [nums $pf] 0 [expr {$n-1}]] : [lrepeat $n 0]}]
if {[llength $gold] != $n} { error "need $n csim predictions, got [llength $gold]" }

file mkdir $run/sw
set app $root/sw/src/main.c
if {[info exists env(PRECISION_REFERENCE)] && $env(PRECISION_REFERENCE) eq "1"} {
    if {!$have} { error "Run HLS first to generate the reference predictions for $name" }
    set app $root/sw/reference/main.c
}
file copy -force $app $run/sw/main.c
set h [open $run/sw/test_data.h w]
puts $h "#ifndef TEST_DATA_H\n#define TEST_DATA_H"
puts $h "#include <stdint.h>\n#define N_IMG $n\n#define HAVE_GOLDEN $have\n"
puts $h "static const uint8_t test_img\[N_IMG\]\[784\] = {"
for {set i 0} {$i < $n} {incr i} { puts $h "{[join [lrange $pix [expr {$i*784}] [expr {$i*784+783}]] ,]}," }
puts $h "};\n\nstatic const uint8_t test_label\[N_IMG\] = {\n[rows $lab 50]\n};\n"
puts $h "static const uint8_t golden_pred\[N_IMG\] = {\n[rows $gold 50]\n};\n#endif"
close $h
puts "test_data.h written for $name"
