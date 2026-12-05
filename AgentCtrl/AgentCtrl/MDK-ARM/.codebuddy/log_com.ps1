param(
    [string]$PortName = "COM18",
    [int]$BaudRate = 115200,
    [int]$Seconds = 120,
    [string]$OutFile = "d:\VsCodeProject\AgentSystem\AgentCtrl\AgentCtrl\MDK-ARM\.codebuddy\com_log.txt"
)

try {
    $port = New-Object System.IO.Ports.SerialPort
    $port.PortName  = $PortName
    $port.BaudRate  = $BaudRate
    $port.Parity    = [System.IO.Ports.Parity]::None
    $port.DataBits  = 8
    $port.StopBits  = [System.IO.Ports.StopBits]::One
    $port.ReadTimeout = 500
    $port.NewLine = "`n"
    $port.Open()
    Write-Host "[OK] $PortName opened, logging $Seconds s -> $OutFile"

    $sw = New-Object System.IO.StreamWriter($OutFile, $false, [System.Text.Encoding]::UTF8)
    $deadline = (Get-Date).AddSeconds($Seconds)
    while ((Get-Date) -lt $deadline) {
        try {
            $line = $port.ReadLine()
            $sw.WriteLine($line)
            $sw.Flush()
        } catch [System.TimeoutException] {
        } catch {
        }
    }
    $sw.Close()
    $port.Close()
    Write-Host "[OK] done"
} catch {
    Write-Host "[ERR] $($_.Exception.Message)"
}
