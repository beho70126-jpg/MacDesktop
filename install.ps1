# Downloads the latest MacDesktop installer, checks its SHA-256 sum and opens it.
# irm https://raw.githubusercontent.com/beho70126-jpg/MacDesktop/main/install.ps1 | iex
& {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue' # the progress bar makes Windows PowerShell download many times slower
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    $from = 'https://github.com/beho70126-jpg/MacDesktop/releases/latest/download'
    $dir = Join-Path $env:TEMP ('MacDesktop-' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory $dir | Out-Null
    $setup = Join-Path $dir 'MacDesktop-Setup.exe'
    $sum = Join-Path $dir 'SHA256.txt'
    try {
        Write-Host 'Downloading MacDesktop...'
        Invoke-WebRequest "$from/MacDesktop-Setup.exe" -OutFile $setup -UseBasicParsing
        Invoke-WebRequest "$from/SHA256.txt" -OutFile $sum -UseBasicParsing
        if ((Get-FileHash $setup -Algorithm SHA256).Hash -ne (Get-Content $sum -Raw).Trim()) {
            throw 'The downloaded file does not match its SHA-256 sum. Nothing was installed.'
        }
        Write-Host 'The file is intact. Opening the installer...'
        # Not -Wait: that would also wait for MacDesktop itself, which the installer starts.
        (Start-Process $setup -PassThru).WaitForExit()
    } finally {
        Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
    }
}
