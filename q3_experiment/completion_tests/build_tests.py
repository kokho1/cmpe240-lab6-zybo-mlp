from pathlib import Path
import subprocess, hashlib
here = Path(__file__).resolve().parent
lab = Path.home() / "Downloads/lab6_source_files/lab6_q2/lab6_q2"
ws = lab/"vitis_ws_ddr"
app = ws/"app_ddr/src"
bsp = ws/"plat_ddr/export/plat_ddr/sw/standalone_ps7_cortexa9_0"
gcc = "C:/Xilinx/2025.1.1/Vitis/gnu/aarch32/nt/gcc-arm-none-eabi/bin/arm-none-eabi-gcc.exe"
def build(mode, code, *extra):
    src = here/(mode+".c")
    src.write_text(code)
    elf = here/(mode+".elf")
    subprocess.run([gcc,"-DSDT","-mcpu=cortex-a9","-mfpu=vfpv3","-mfloat-abi=hard","-O0","-g3",
        f"-specs={bsp}/Xilinx.spec",f"-I{bsp}/include",f"-I{app}",f"-I{here.parent}", *extra,
        src,f"-T{app}/lscript.ld",f"-L{bsp}/lib","-Wl,--start-group","-lxilstandalone","-lxiltimer",
        "-lxil","-lgcc","-lc","-Wl,--end-group","-o",elf],check=True)
    print(mode,hashlib.sha256(elf.read_bytes()).hexdigest(),flush=True)
base = (app/"main.c").read_text()
assert base.count("#define FLUSH_CACHE 1") == 1
for mode, value in [("flush_off",0),("flush_on",1)]:
    build(mode,base.replace("#define FLUSH_CACHE 1",f"#define FLUSH_CACHE {value}"))
src = (here.parent/"bench.c").read_text()
src = src[:src.index("static void run(void)")] + '#include "completion.inc"\n' + src[src.index("static u32 result"):]

src = src.replace("for (int i = 0; i < N_IMG; i++) {\n        XTime_GetTime(t);",
    'printf("policy=%d (0=continuous,1=spaced,2=interrupt) cache_flush=1\\r\\n", POLICY);\n'
    '    if (initialize_completion()) {puts("IRQ setup failed");return 1;}\n'
    '    for (int i = 0; i < N_IMG; i++) {\n        XTime_GetTime(t);')
src = src.replace("int failed = score();", "int failed = score();\n    status_reads = 0; irq_count = 0;")
src = src.replace("failed |= score();", 'printf("batch_status_reads=%u reads_per_image=%.3f done_interrupts=%u\\r\\n", status_reads,(double)status_reads/N_IMG,irq_count);\n    failed |= score();')
for policy,mode in enumerate(["continuous","spaced","interrupt"]):
    build(mode,src,f"-DPOLICY={policy}","-DLITE=0","-DOPT_PACK=0")
