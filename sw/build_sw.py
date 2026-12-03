# CMPE 240 Lab 6 - Vitis 2025.x build of the platform and the bare-metal app for one design point
#
# Usage (from the lab6_q2 folder, after vivado/build_hw.tcl made vivado/sol1.xsa):
#   vitis -s sw/build_sw.py sol1
#
# Output: vitis_ws_sol1/app_sol1/build/app_sol1.elf

from pathlib import Path
import os
import sys
import shutil
import stat
import vitis

sol = sys.argv[1] if len(sys.argv) > 1 else "sol1"
root = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
xsa = os.path.join(root, "vivado", sol + ".xsa")
src = os.path.join(root, "sw", "src")
ws = os.path.join(root, "vitis_ws_" + sol)

# The precision sweep keeps each width's XSA, generated test_data.h and ELF together.
precision = sol == "precision"
if precision:
    if len(sys.argv) != 3 or not sys.argv[2].replace("_", "").isalnum():
        sys.exit("Usage: vitis -s sw/build_sw.py precision <point>")
    sol = sys.argv[2]
    run = os.path.join(root, "precision_study", "runs", sol)
    xsa = os.path.join(run, sol + ".xsa")
    src = os.path.join(run, "sw")
    ws = os.path.join(run, "vitis_ws")

if not os.path.exists(xsa):
    sys.exit("ERROR: %s not found - run vivado/build_hw.tcl %s first" % (xsa, sol))
if not os.path.exists(os.path.join(src, "test_data.h")):
    sys.exit("ERROR: test_data.h missing from " + src)

if os.path.exists(ws):
    # Vitis copies some files as read-only; Windows cannot delete those until the flag is cleared
    def _force_remove(func, path, exc):
        os.chmod(path, stat.S_IWRITE)
        func(path)
    shutil.rmtree(ws, onexc=_force_remove)

client = vitis.create_client()
try:
    client.set_workspace(path=ws)

    plat_name = "plat_" + sol
    domain = "standalone_ps7_cortexa9_0"

    plat = client.create_platform_component(
        name=plat_name,
        hw_design=xsa,
        os="standalone",
        cpu="ps7_cortexa9_0",
        domain_name=domain,
    )
    plat.build()

    xpfm = os.path.join(ws, plat_name, "export", plat_name, plat_name + ".xpfm")

    app_name = "app_" + sol
    app = client.create_app_component(
        name=app_name,
        platform=xpfm,
        domain=domain,
        template="empty_application",
    )
    app.import_files(from_loc=src, files=["main.c", "test_data.h"], dest_dir_in_cmp="src")
    app.build()

    elf = os.path.join(ws, app_name, "build", app_name + ".elf")
    if not os.path.exists(elf):
        sys.exit("ERROR: app build failed - %s not created" % elf)
    if precision:
        # Export the boot files from the same platform as the executable.
        hw = os.path.join(ws, plat_name, "hw", "sdt")
        bits = list(Path(hw).glob("*.bit"))
        if len(bits) != 1:
            sys.exit("Expected one platform bitstream under " + hw)
        shutil.copy2(bits[0], os.path.join(run, "board.bit"))
        shutil.copy2(os.path.join(hw, "ps7_init.tcl"), run)
        shutil.copy2(elf, os.path.join(run, "app.elf"))
    print("=== %s done: %s ===" % (sol, elf))
finally:
    vitis.dispose()
