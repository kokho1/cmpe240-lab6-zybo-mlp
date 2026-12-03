from pathlib import Path
import subprocess, hashlib, os
here = Path(__file__).resolve().parent
lab = here.parent.parent
ws = lab/"vitis_ws_ddr"
app = ws/"app_ddr/src"
bsp = ws/"plat_ddr/export/plat_ddr/sw/standalone_ps7_cortexa9_0"
gcc = os.environ.get("ARM_GCC", "arm-none-eabi-gcc")
def build(mode, *extra):
    src = here/(mode+".c")
    elf = here/(mode+".elf")
    subprocess.run([gcc,"-DSDT","-mcpu=cortex-a9","-mfpu=vfpv3","-mfloat-abi=hard","-O0","-g3",
        f"-specs={bsp}/Xilinx.spec",f"-I{bsp}/include",f"-I{app}",f"-I{here.parent}", *extra,
        src,f"-T{app}/lscript.ld",f"-L{bsp}/lib","-Wl,--start-group","-lxilstandalone","-lxiltimer",
        "-lxil","-lgcc","-lc","-Wl,--end-group","-o",elf],check=True)
    print(mode,hashlib.sha256(elf.read_bytes()).hexdigest(),flush=True)
for mode in ("flush_off", "flush_on"):
    build(mode)
for policy, mode in enumerate(("continuous", "spaced", "interrupt")):
    build(mode, f"-DPOLICY={policy}", "-DLITE=0", "-DOPT_PACK=0")
