# From an AMD tools prompt: xtclsh run_lab6.tcl all COM8
set root [file dirname [file normalize [info script]]]
set mode [lindex $argv 0]
set port [string toupper [lindex $argv 1]]
if {$mode eq ""} { set mode build }
if {$argc > 2 || $mode ni {plan build board all} ||
    ($mode in {all board} && ![regexp {^COM[1-9][0-9]*$} $port]) ||
    ($mode in {plan build} && $port ne "")} {
    puts stderr "Usage: xtclsh run_lab6.tcl plan | build | board COM8 | all COM8"
    exit 1
}
set hardwarePoints {base in2 w8 acc12 act9}
set extraHls {in16_1 w6 acc11 act8}

proc run {args} {
    puts ">> [join $args { }]"
    flush stdout
    exec {*}$args >@ stdout 2>@1
}

proc need {path} {
    if {![file isfile $path] || [file size $path] == 0} { error "Missing build output: $path" }
}

proc readFile {name} {
    set f [open $name r]
    try { return [read $f] } finally { close $f }
}

proc points {} {
    set result [list [list base ""]]
    foreach w {8 4 3 2} { lappend result [list in$w "-DIN_W=$w -DIN_I=2"] }
    lappend result [list in16_1 "-DIN_W=16 -DIN_I=1"]
    foreach w {12 10 9 8 7 6 5} { lappend result [list w$w "-DW1_W=$w -DW2_W=$w"] }
    foreach w {24 20 16 14 13 12 11 10} { lappend result [list acc$w "-DACC_W=$w -DACC_I=7"] }
    foreach w {14 12 11 10 9 8 7} { lappend result [list act$w "-DACT_W=$w -DACT_IN_W=$w"] }
    return $result
}

proc precision {} {
    global root hardwarePoints extraHls
    set study [file join $root precision_study]
    set labels [regexp -all -inline {\d+} [readFile $study/src/y_test.dat]]
    if {[llength $labels] != 5000} { error "Expected 5000 precision labels" }
    set csv [open $root/logs/precision.csv w]
    try {
        puts $csv "point,correct,images,accuracy,drop_percentage_points,verdict"
        foreach point [points] {
            lassign $point name flags
            set dir [file join $study runs $name]
            file mkdir $dir
            cd $dir
            set ::env(PT_FLAGS) $flags
            set ::env(LAB6_CSIM_ONLY) [expr {$name ni $hardwarePoints && $name ni $extraHls}]
            run vitis-run --mode hls --tcl $study/flow/hls.tcl
            set predictions [split [string trim [readFile hls/hls/csim/build/preds_baseline.txt]] \n]
            if {[llength $predictions] != 5000} { error "$name produced an incomplete prediction file" }
            set correct 0
            foreach pred $predictions label $labels {
                if {![regexp {^[0-9]$} $pred]} { error "Invalid digit for $name" }
                if {$pred == $label} { incr correct }
            }
            set accuracy [expr {$correct/50.0}]
            if {$name eq "base"} { set baseline $correct }
            set lost [expr {$baseline-$correct}]
            puts $csv [format "%s,%d,5000,%.2f,%.2f,%s" $name $correct $accuracy [expr {$lost/50.0}] [expr {$lost>50?"FAIL":"PASS"}]]
            flush $csv
            if {!$::env(LAB6_CSIM_ONLY)} { need hls/hls/impl/ip/component.xml }
            if {$name in $hardwarePoints} {
                run xtclsh $study/flow/golden.tcl $name
                run vivado -mode batch -source $study/flow/vivado.tcl -tclargs $name
                cd $root
                run vitis -s sw/build_sw.py precision $name
                foreach out {app.elf board.bit ps7_init.tcl} { need $dir/$out }
            }
        }
    } finally { close $csv; cd $root }
}

proc build {} {
    global root
    cd $root
    if {![info exists ::env(ARM_GCC)] && [auto_execok arm-none-eabi-gcc] eq "" &&
        [info exists ::env(XILINX_VITIS)]} {
        set gcc [file join [file dirname $::env(XILINX_VITIS)] gnu aarch32 nt gcc-arm-none-eabi bin arm-none-eabi-gcc.exe]
        if {[file isfile $gcc]} { set ::env(ARM_GCC) $gcc }
    }
    foreach sol {sol1 sol2 sol3 sol4 ddr} {
        run vitis-run --mode hls --tcl run_$sol.tcl
        need $sol/hls/impl/ip/component.xml
        run vivado -mode batch -source vivado/build_hw.tcl -tclargs $sol
        need vivado/$sol.xsa
        set sw [expr {$sol eq "ddr" ? "sw_ddr" : "sw"}]
        run vitis -s $sw/build_sw.py $sol
        need vitis_ws_$sol/app_$sol/build/app_$sol.elf
    }
    run powershell -NoProfile -ExecutionPolicy Bypass -File tests/sol4_axi/run.ps1
    run python q3_experiment/trace.py
    run python q3_experiment/build.py
    run python q3_experiment/completion_tests/build_tests.py
    precision
}

proc capture {name args} {
    global root port
    # Open UART before programming; wait for the last printed line before the next reset.
    set serial [open [format {\\.\%s} $port] r+]
    try {
        fconfigure $serial -mode 115200,n,8,1 -handshake none -blocking 0 -translation binary -sysbuffer 65536
        read $serial
        set log [open [file join $root logs uart "$name-[clock seconds].txt"] wb]
        try {
            run xsdb {*}$args
            set deadline [expr {[clock seconds]+120}]
            set output ""
            while {[clock seconds] < $deadline} {
                set chunk [read $serial]
                if {$chunk ne ""} {
                    puts -nonewline $log $chunk
                    append output $chunk
                    if {[regexp -nocase {=== done ===[\r\n]} $output]} {
                        puts "$name finished. See logs/uart."
                        return
                    }
                }
                after 50
            }
            error "Timed out waiting for $name on $port. See logs/uart."
        } finally { close $log }
    } finally { close $serial }
}

proc board {} {
    global root hardwarePoints port
    file mkdir $root/logs/uart
    cd $root
    foreach sol {sol1 sol2 sol3 sol4 ddr} { capture $sol run_board.tcl $sol }
    foreach name $hardwarePoints { capture precision_$name precision_study/flow/board.tcl $name }
    foreach mode {lite before after} {
        run powershell -NoProfile -ExecutionPolicy Bypass -File q3_experiment/measure.ps1 -Mode $mode -Port $port
    }
    foreach mode {flush_off continuous spaced interrupt flush_on} {
        run powershell -NoProfile -ExecutionPolicy Bypass -File q3_experiment/completion_tests/measure.ps1 -Mode $mode -Port $port
    }
}

if {$mode eq "plan"} {
    puts "Build: sol1 sol2 sol3 sol4 ddr; Sol 4 AXI test; DDR burst trace; Q3 benchmark ELFs."
    puts "Precision: [llength [points]] C simulations; HLS/co-simulation for [concat $hardwarePoints $extraHls]; implement $hardwarePoints."
    puts "Board: four solutions, DDR, five precision points, then paired, cache and completion tests."
    exit 0
}
if {[catch {
    if {$mode in {all build}} { file mkdir $root/logs; build }
    if {$mode in {all board}} { board }
} message]} {
    puts stderr "Lab 6 stopped: $message"
    exit 1
}
puts "Lab 6 $mode finished."
