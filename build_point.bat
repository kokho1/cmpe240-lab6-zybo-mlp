@echo off
REM CMPE 240 Lab 6 - build one design point end to end.
REM Usage (cmd, not PowerShell), from the lab6_q2 folder:
REM   call C:\Xilinx\<version>\Vitis\settings64.bat
REM   build_point.bat sol1
REM Steps: HLS (csim, csynth, cosim, export IP) -> Vivado (bitstream, reports, XSA) -> Vitis (app .elf)

set SOL=%1
if "%SOL%"=="" set SOL=sol1
if not exist logs mkdir logs

echo === [1/3] Vitis HLS: run_%SOL%.tcl ===
call vitis-run --mode hls --tcl run_%SOL%.tcl
if errorlevel 1 goto fail

echo === [2/3] Vivado: block design, implementation, bitstream ===
call vivado -mode batch -source vivado/build_hw.tcl -tclargs %SOL% -log logs\vivado_%SOL%.log -journal logs\vivado_%SOL%.jou
if errorlevel 1 goto fail

echo === [3/3] Vitis: platform and app ===
call vitis -s sw/build_sw.py %SOL%
if errorlevel 1 goto fail

echo.
echo === %SOL% built. Open the serial terminal (115200), then run: xsdb run_board.tcl %SOL% ===
goto end

:fail
echo === %SOL% FAILED - check the log above ===
exit /b 1

:end
