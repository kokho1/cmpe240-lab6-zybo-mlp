from pathlib import Path
import shutil
import tempfile
import subprocess

here = Path(__file__).resolve().parent
original = Path.home() / "Downloads/lab6_source_files/lab6_q2/lab6_q2/ddr/hls/sim"
with tempfile.TemporaryDirectory(prefix="q3-xsim-") as tmp:
    work = Path(tmp) / "verilog"
    shutil.copytree(original / "verilog", work)
    shutil.copytree(original / "tv", Path(tmp) / "tv")
    tb = work / "mlp_top.autotb.v"
    src = tb.read_text()
    assert src.count("endmodule") == 1
    tb.write_text(src.replace("endmodule", (here / "monitor.vh").read_text() + "\nendmodule"))
    result = subprocess.run(["cmd", "/c", "run_xsim.bat"], cwd=work, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, encoding="utf-8", errors="replace")
    lines = [s for s in result.stdout.splitlines() if s.startswith("TRACE ")]
    if result.returncode or not lines or not lines[-1].startswith("TRACE DONE"):
        raise RuntimeError(result.stdout[-4000:])
    addresses = [s.split(" addr=")[1] for s in lines if s.startswith("TRACE AR")]
    beats = [s.split(" last=")[1] for s in lines if s.startswith("TRACE R")]
    assert addresses == ["0000000000000000 len=15 size=2", "0000000000000040 len=8 size=2"]
    assert beats == ["0"] * 15 + ["1"] + ["0"] * 8 + ["1"]
    print("\n".join(lines))
