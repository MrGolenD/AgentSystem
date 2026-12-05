param(
    [string]$ProjPath = "d:\VsCodeProject\AgentSystem\AgentCtrl\AgentCtrl\MDK-ARM\AgentCtrl.uvprojx",
    [string]$AxF      = "d:\VsCodeProject\AgentSystem\AgentCtrl\AgentCtrl\MDK-ARM\AgentCtrl\AgentCtrl.axf",
    [string]$BinPath  = "d:\VsCodeProject\AgentSystem\AgentCtrl\AgentCtrl\MDK-ARM\.codebuddy\app.bin",
    [string]$LogPath  = "d:\VsCodeProject\AgentSystem\AgentCtrl\AgentCtrl\MDK-ARM\.codebuddy\build_log.txt",
    [switch]$NoFlash
)

if (-not (Test-Path $AxF)) { Write-Host "[ERR] axf not found"; exit 1 }
$t0 = (Get-Item $AxF).LastWriteTime

& "D:\Keil_v5\UV4\UV4.exe" -b $ProjPath -j0 -o $LogPath | Out-Null
$rc = $LASTEXITCODE
Write-Host "Build rc=$rc"

# UV4 命令行编译是异步的：等待 axf 时间戳真正更新
$waited = 0
for ($i = 0; $i -lt 240; $i++) {
    Start-Sleep -Milliseconds 250
    $waited += 0.25
    if ((Get-Item $AxF).LastWriteTime -gt $t0) { break }
}
$t1 = (Get-Item $AxF).LastWriteTime
Write-Host "axf updated: $t0 -> $t1 (waited ${waited}s)"
if ($t1 -le $t0) { Write-Host "[ERR] axf NOT updated, abort"; exit 1 }

& "D:\Keil_v5\ARM\ARMCC\bin\fromelf.exe" --bin --output $BinPath $AxF | Out-Null
Write-Host "fromelf rc=$LASTEXITCODE"

if ($NoFlash) { Write-Host "skip flash"; exit 0 }

& "C:\Program Files (x86)\STMicroelectronics\STM32 ST-LINK Utility\ST-LINK Utility\ST-LINK_CLI.exe" -c SWD -P $BinPath 0x08000000 -V -Rst -Run 2>&1 | Select-Object -Last 3
Write-Host "[OK] flashed"
