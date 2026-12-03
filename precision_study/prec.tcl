# xtclsh prec.tcl input|weight|acc|act <width> [hls|board]   |   xtclsh prec.tcl base [hls|board]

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
