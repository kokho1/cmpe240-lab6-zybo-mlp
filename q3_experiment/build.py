from pathlib import Path
import subprocess
import hashlib
import os

here = Path(__file__).resolve().parent
lab = here.parent
gcc = os.environ.get("ARM_GCC", "arm-none-eabi-gcc")
for mode, platform, optimize in [("lite", "sol1", 0), ("before", "ddr", 0), ("after", "ddr", 1)]:
    ws = lab / f"vitis_ws_{platform}"
    app = ws / f"app_{platform}" / "src"
    bsp = ws / f"plat_{platform}/export/plat_{platform}/sw/standalone_ps7_cortexa9_0"
    elf = here / f"{mode}.elf"
    flags = ["-DSDT", "-mcpu=cortex-a9", "-mfpu=vfpv3", "-mfloat-abi=hard",
             "-O0", "-g3", f"-specs={bsp}/Xilinx.spec", f"-I{bsp}/include", f"-I{app}",
             f"-DLITE={int(platform == 'sol1')}", f"-DOPT_PACK={optimize}"]
    subprocess.run([gcc, *flags, here/"bench.c", f"-T{app}/lscript.ld", f"-L{bsp}/lib",
                    "-Wl,--start-group", "-lxilstandalone", "-lxiltimer", "-lxil", "-lgcc", "-lc",
                    "-Wl,--end-group", "-o", elf], check=True)
    print(mode, hashlib.sha256(elf.read_bytes()).hexdigest())
