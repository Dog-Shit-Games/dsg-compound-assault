# Visual test only. Stage the packaged files in a separate profile, never the live server.
[CmdletBinding()]
param(
    [switch]$FreeRoam,
    [switch]$Primary,
    [switch]$StageOnly
)
$ErrorActionPreference = 'Stop'
if ($Primary -and !$FreeRoam) { throw '-Primary requires an operator-requested -FreeRoam session.' }
if (!$StageOnly) {
    if (Get-Process DayZDiag_x64,DayZ_x64 -ErrorAction SilentlyContinue) { throw 'DayZ is already running.' }
    Add-Type -AssemblyName System.Windows.Forms
    if ($Primary) {
        $screen = [System.Windows.Forms.Screen]::PrimaryScreen
    } else {
        $screen = [System.Windows.Forms.Screen]::AllScreens |
            Where-Object { -not $_.Primary -and $_.WorkingArea.Width -ge 1400 -and $_.WorkingArea.Height -ge 820 } |
            Select-Object -First 1
        if (!$screen) { throw 'A secondary display with room for a 1280 x 720 client is required.' }
    }
}
$root = Split-Path $PSScriptRoot
$game = $env:DSG_DAYZ
if (!$game) { $game = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Steam\steamapps\common\DayZ' }
$run = Join-Path $root ('build\inspection\' + [guid]::NewGuid().ToString('N'))
$profile = New-Item -ItemType Directory -Path "$run\profile" -Force
$python = Join-Path $root '.venv\Scripts\python.exe'
if (!(Test-Path -LiteralPath $python)) { $python = 'python' }
Push-Location $root
try {
    & $python -c "from tools.engine import stage, ROOT; import sys; from pathlib import Path; run=Path(sys.argv[1]);stage(ROOT/'dist/Sirocco-dev.zip',run/'@DSG-Compound-Assault',run/'dayzOffline.Sirocco')" $run
    if ($LASTEXITCODE) { throw 'Package staging failed' }
} finally { Pop-Location }
$entry = if ($FreeRoam) { 'roam.c' } else { 'inspect.c' }
Copy-Item -LiteralPath "$root\tests\$entry" -Destination "$run\dayzOffline.Sirocco\init.c"
if ($StageOnly) {
    Write-Output $run
    return
}
$width = 1280
$height = 720
$x = $screen.WorkingArea.X + 36
$y = $screen.WorkingArea.Y + 50
if ($Primary) {
    $bounds = $screen.WorkingArea
    $scale = [Math]::Floor([Math]::Min(120.0, [Math]::Min(($bounds.Width-80)/16, ($bounds.Height-100)/9)))
    if ($scale -lt 1) { throw 'No room for a client on the primary display.' }
    $width = 16 * $scale
    $height = 9 * $scale
    $x = $bounds.X + [int](($bounds.Width-$width)/2)
    $y = $bounds.Y + [int](($bounds.Height-$height)/2)
}
@"
Windowed=1;
WinX=$x;
WinY=$y;
WindowWidth=$width;
WindowHeight=$height;
"@ | Set-Content -LiteralPath "$run\inspect.cfg" -Encoding ascii
$argsList = @(
    ('"-mod=' + $run + '\@DSG-Compound-Assault"'), ('"-mission=' + $run + '\dayzOffline.Sirocco"'),
    ('"-profiles=' + $profile.FullName + '"'), ('"-cfg=' + $run + '\inspect.cfg"'),
    '-noSound','-doLogs','-noSplash','-noPause','-window',"-x=$width","-y=$height")
if ($FreeRoam) {
    $proc = Start-Process -FilePath "$game\DayZDiag_x64.exe" -WorkingDirectory $game -ArgumentList $argsList -PassThru -WindowStyle Normal
    Write-Output "Free roam PID $($proc.Id). Logs in $run\profile"
    for ($i=0; $i -lt 60; $i++) {
        if ($proc.HasExited) { throw "DayZ exited during startup. Check $run\profile" }
        if (Select-String -Path "$run\profile\script*.log" -SimpleMatch '[DSG.PREVIEW] Ready at south gate' -Quiet -ErrorAction SilentlyContinue) {
            Write-Output 'Ready at the south gate. Exit through the DayZ menu when finished.'
            return
        }
        Start-Sleep -Seconds 1
    }
    throw "Startup unconfirmed. Client left running. Check $run\profile before retrying."
}
$argsList += '-limitFPS=45','-noCrashDialog'
Write-Output "Inspect the gate, yard, approach and east entrance. Logs in $run"
$proc = Start-Process -FilePath "$game\DayZDiag_x64.exe" -WorkingDirectory $game -WindowStyle Hidden -ArgumentList $argsList -PassThru
if (!$proc.WaitForExit(110000)) {
    Stop-Process -InputObject $proc
    throw 'Inspection timed out'
}
$scriptLog = Get-Content "$run\profile\script*.log" -Raw
foreach ($point in 'Ready at south gate','yard','approach','east') {
    if ($scriptLog -notmatch ("\[DSG\.PREVIEW\] " + $point)) { throw "Missed $point" }
}
if ($scriptLog -match 'Virtual Machine Exception|Can.t compile' -or $proc.ExitCode -notin @(0,-1)) {
    throw "Client failed, exit $($proc.ExitCode)"
}
Write-Output 'Four viewpoints visited. Confirm rendering visually.'
