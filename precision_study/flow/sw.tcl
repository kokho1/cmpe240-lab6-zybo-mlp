# Vitis stage: platform + standalone BSP (xsct), then the bare-metal app (one gcc call)
# xsct flow/sw.tcl <name>
# xsct 2025.1 still creates platforms, but its "app build" no longer passes the BSP paths,
# so the app is compiled directly against the generated BSP.
# The -D names and flow/compat map the Vitis (SDT) BSP names used in main.c to the xsct BSP.

set root [file normalize [file join [file dirname [info script]] ..]]
set name [lindex $argv 0]
set run  [file join $root runs $name]

file delete -force $run/ws
setws $run/ws
platform create -name plat -hw $run/$name.xsa -os standalone -proc ps7_cortexa9_0 -out $run/ws
platform write
platform generate
app create -name app -platform plat -domain standalone_domain -template {Empty Application(C)}   ;# for lscript.ld

set bsp $run/ws/plat/export/plat/sw/plat/standalone_domain
set gcc $env(XILINX_VITIS)/gnu/aarch32/nt/gcc-arm-none-eabi/bin/arm-none-eabi-gcc.exe
if {![file isfile $gcc]} {
    set gcc [file join [file dirname $env(XILINX_VITIS)] gnu aarch32 nt gcc-arm-none-eabi bin arm-none-eabi-gcc.exe]
}
exec $gcc -mcpu=cortex-a9 -mfpu=vfpv3 -mfloat-abi=hard -O0 -g3 \
    -DXPAR_CPU_CORE_CLOCK_FREQ_HZ=XPAR_CPU_CORTEXA9_CORE_CLOCK_FREQ_HZ \
    -DXPAR_MLP_TOP_0_BASEADDR=XPAR_MLP_TOP_0_S_AXI_CTRL_BASEADDR \
    -I$bsp/bspinclude/include -I$root/flow/compat $run/sw/main.c -o $run/app.elf \
    -T $run/ws/app/src/lscript.ld -specs=$run/ws/app/src/Xilinx.spec \
    -L$bsp/bsplib/lib -Wl,--start-group,-lxil,-lgcc,-lc,--end-group
puts [exec [string map {gcc.exe size.exe} $gcc] $run/app.elf]
