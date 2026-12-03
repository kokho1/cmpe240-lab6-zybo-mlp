$ErrorActionPreference = 'Stop'
$rtl = Join-Path $PSScriptRoot '../../sol4/hls/syn/verilog'
Push-Location $rtl
try {
    Copy-Item (Join-Path $PSScriptRoot 'q4_vectors.txt') .
    $sources = @(Get-ChildItem -File -Filter '*.v' | Select-Object -ExpandProperty Name)
    & xvlog.bat --sv (Join-Path $PSScriptRoot 'axi_tb.sv') @sources
    if ($LASTEXITCODE) { throw 'xvlog failed' }
    & xelab.bat work.axi_lite_tb -s boardcheck
    if ($LASTEXITCODE) { throw 'xelab failed' }
    & xsim.bat boardcheck -R | Tee-Object -FilePath boardcheck.log
    if ($LASTEXITCODE -or !(Select-String -Quiet -Path boardcheck.log -SimpleMatch 'AXI-Lite RTL PASS: 20/20')) {
        throw 'AXI-Lite register test failed'
    }
} finally {
    Pop-Location
}
