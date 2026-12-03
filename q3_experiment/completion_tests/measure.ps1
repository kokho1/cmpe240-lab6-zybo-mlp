param(
    [Parameter(Mandatory)][ValidateSet('flush_off','flush_on','continuous','spaced','interrupt')][string]$Mode,
    [string]$Port = 'COM3'
)
$ErrorActionPreference = 'Stop'
$uart = New-Object System.IO.Ports.SerialPort($Port,115200,'None',8,'One')
$uart.ReadTimeout = 1000
$capture = Join-Path $PSScriptRoot ("uart-{0}-{1}.txt" -f $Mode,(Get-Date -Format 'yyyyMMdd-HHmmss'))
try {
    $uart.Open()
    $uart.DiscardInBuffer()
    & 'C:/Xilinx/2025.1.1/Vitis/bin/xsdb.bat' "$PSScriptRoot/board.tcl" $Mode
    if ($LASTEXITCODE) {throw "XSDB failed"}
    $end = (Get-Date).AddSeconds(90)
    do {
        try { $line = $uart.ReadLine().TrimEnd() }
        catch [TimeoutException] { continue }
        Add-Content -LiteralPath $capture -Value $line
        Write-Output $line
        if ($line -in @('DONE','=== DONE ===')) {return}
    } while ((Get-Date) -lt $end)
    throw "UART timed out. Check $capture"
} finally {
    $uart.Dispose()
}


