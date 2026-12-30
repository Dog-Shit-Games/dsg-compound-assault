# Visual test only. Stage the packaged files in a separate profile, never the live server.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
$screen = [System.Windows.Forms.Screen]::AllScreens |
    Where-Object { -not $_.Primary -and $_.WorkingArea.Width -ge 1400 -and $_.WorkingArea.Height -ge 820 } |
    Select-Object -First 1
if (!$screen) { throw 'A secondary display with room for a 1280 x 720 client is required.' }
if (Get-Process DayZDiag_x64,DayZ_x64 -ErrorAction SilentlyContinue) { throw 'DayZ is already running.' }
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
Copy-Item -LiteralPath "$root\tests\inspect.c" -Destination "$run\dayzOffline.Sirocco\init.c"
$x = $screen.WorkingArea.X + 36
$y = $screen.WorkingArea.Y + 50
@"
Windowed=1;
WinX=$x;
WinY=$y;
WindowWidth=1280;
WindowHeight=720;
"@ | Set-Content -LiteralPath "$run\inspect.cfg" -Encoding ascii
$argsList = @(
    ('"-mod=' + $run + '\@DSG-Compound-Assault"'), ('"-mission=' + $run + '\dayzOffline.Sirocco"'),
    ('"-profiles=' + $profile.FullName + '"'), ('"-cfg=' + $run + '\inspect.cfg"'),
    '-noSound','-doLogs','-noSplash','-noPause','-window','-x=1280','-y=720','-limitFPS=45','-noCrashDialog')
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
