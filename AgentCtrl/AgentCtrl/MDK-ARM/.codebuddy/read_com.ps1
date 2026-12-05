param(
    [string]$PortName = "COM18",
    [int]$BaudRate = 115200,
    [int]$Seconds = 6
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
    Write-Host "[OK] $PortName opened at $BaudRate"

    $sb = New-Object System.Text.StringBuilder
    $deadline = (Get-Date).AddSeconds($Seconds)
    while ((Get-Date) -lt $deadline) {
        try {
            $line = $port.ReadLine()
            [void]$sb.AppendLine($line)
        } catch [System.TimeoutException] {
        } catch {
        }
    }
    $port.Close()
    Write-Host "----- RAW OUTPUT BEGIN -----"
    Write-Host $sb.ToString()
    Write-Host "----- RAW OUTPUT END (len=$($sb.Length)) -----"
} catch {
    Write-Host "[ERR] $($_.Exception.Message)"
}
