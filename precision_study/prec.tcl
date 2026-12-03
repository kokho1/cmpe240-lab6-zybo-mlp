# Precision study, one line per design point:
#   xtclsh prec.tcl <family> <width> [hls|board]
#     family: input | weight | acc | act      (only that family changes, the rest stays default)
#     hls   = accuracy + synthesis only (~10 min), board = full build and run on the Zybo
#   e.g.  xtclsh prec.tcl weight 8          ->  runs/w8,   -DW1_W=8 -DW2_W=8
#         xtclsh prec.tcl acc 11 hls        ->  runs/acc11, -DACC_W=11 -DACC_I=7
#         xtclsh prec.tcl base              ->  runs/base,  original widths

lassign $argv fam w mode
switch -- $fam {
    input  { set name in$w;  set flags "-DIN_W=$w -DIN_I=2" }
    weight { set name w$w;   set flags "-DW1_W=$w -DW2_W=$w" }
    acc    { set name acc$w; set flags "-DACC_W=$w -DACC_I=7" }
    act    { set name act$w; set flags "-DACT_W=$w -DACT_IN_W=$w" }
    base   { set name base;  set flags ""; set mode $w }
    default {
        puts "usage: xtclsh prec.tcl input|weight|acc|act <width> \[hls|board\]   or   xtclsh prec.tcl base \[hls|board\]"
        exit 1
    }
}
if {$fam ne "base" && ![string is integer -strict $w]} { puts "width must be a number"; exit 1 }

puts ">> $name  $flags"
set argv [list $name $flags {*}$mode]
source [file join [file dirname [info script]] flow.tcl]
