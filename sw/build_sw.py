# CMPE 240 Lab 6 - Vitis 2025.x build of the platform and the bare-metal app for one design point
#
# Usage (from the lab6_q2 folder, after vivado/build_hw.tcl made vivado/sol1.xsa):
#   vitis -s sw/build_sw.py sol1
#
# Output: vitis_ws_sol1/app_sol1/build/app_sol1.elf

import os
import sys
import shutil
import stat
import vitis

sol = sys.argv[1] if len(sys.argv) > 1 else "sol1"
root = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
xsa = os.path.join(root, "vivado", sol + ".xsa")
src = os.path.join(root, "sw", "src")
if sol == "sol4":
    # Use the same board benchmark as Solution 3 for timing comparisons.
    src = os.path.join(root, "vitis_ws_sol3", "app_sol3", "src")
ws = os.path.join(root, "vitis_ws_" + sol)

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
    vitis.dispose()
    sys.exit("ERROR: app build failed - %s not created" % elf)
print("=== %s done: %s ===" % (sol, elf))
vitis.dispose()
