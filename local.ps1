# Windows only. Only Start -AI launches an interactive client.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Check','Test','Start','Stop','Logs')][string]$Action,
    [string]$ServerRoot = "${env:ProgramFiles(x86)}\Steam\steamapps\common\DayZServer",
    [switch]$AI,
    [switch]$Primary
)
$ErrorActionPreference = 'Stop'
$root = Join-Path $PSScriptRoot 'local'
$dist = Join-Path $PSScriptRoot 'dist'
$exe = Join-Path $ServerRoot 'DayZServer_x64.exe'
$state = Join-Path $root 'process.json'
$profile = Join-Path $root 'profile'
$dayz = $env:DSG_DAYZ
if (!$dayz) { $dayz = Join-Path ${env:ProgramFiles(x86)} 'Steam\steamapps\common\DayZ' }
$diag = Join-Path $dayz 'DayZDiag_x64.exe'
$python = Join-Path $PSScriptRoot '.venv\Scripts\python.exe'
if (!(Test-Path -LiteralPath $python)) { $python = 'python' }
if ($Primary -and (!$AI -or $Action -ne 'Start')) { throw 'Use -Primary only for Start -AI.' }
if ($AI) {
    if ($Action -notin 'Test','Start') { throw 'Use Test -AI or Start -AI. Exit the client to end play.' }
    if (Get-Process DayZDiag_x64,DayZ_x64,DayZServer_x64 -ErrorAction SilentlyContinue) {
        throw 'DayZ already running. Close it before starting AI practice.'
    }
    $launcher = Join-Path $PSScriptRoot 'tools\assault.py'
    if ($Action -eq 'Test') {
        & $python $launcher test
        if ($LASTEXITCODE) { throw 'AI test failed.' }
        return
    }
    Add-Type -AssemblyName System.Windows.Forms
    $display = [System.Windows.Forms.Screen]::AllScreens |
        Where-Object { $_.Primary -eq $Primary.IsPresent -and $_.WorkingArea.Width -ge 1400 -and $_.WorkingArea.Height -ge 820 } |
        Select-Object -First 1
    if (!$display) { throw 'Requested display unavailable.' }
    $area = $display.WorkingArea
    $scale = [int][Math]::Floor([Math]::Min(120.0, [Math]::Min(($area.Width-80)/16, ($area.Height-100)/9)))
    $w = 16*$scale
    $h = 9*$scale
    $x = $area.X + [int](($area.Width-$w)/2)
    $y = $area.Y + [int](($area.Height-$h)/2)
    $tag = [guid]::NewGuid().ToString('N')
    $out = Join-Path $PSScriptRoot "build\ai\$tag"
    New-Item -ItemType Directory -Path (Split-Path $out) -Force | Out-Null
    $proc = Start-Process -FilePath $python -ArgumentList @('-u', ('"' + $launcher + '"'), 'play', '--window', $x, $y, $w, $h) -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru -RedirectStandardOutput "$out.log" -RedirectStandardError "$out.err"
    Write-Output "AI session manager $($proc.Id). Startup logs in $out.log and $out.err"
    return
}
if ($Action -eq 'Test') {
    & $python (Join-Path $PSScriptRoot 'build.py')
    if ($LASTEXITCODE -ne 0) { throw 'Development build failed.' }
    & $python (Join-Path $PSScriptRoot 'tools\engine.py')
    if ($LASTEXITCODE -ne 0) { throw 'Diagnostic acceptance failed.' }
    return
}
if ($Action -eq 'Check') {
    if (!(Test-Path -LiteralPath $exe)) {
        Write-Output 'Standalone DayZ Server unavailable for Start. Test uses DayZDiag independently.'
    } else {
        Get-Item -LiteralPath $exe | Select-Object FullName, Length, @{n='Version';e={$_.VersionInfo.FileVersion}}
    }
    foreach ($path in @($diag, "$dist\@DSG-Compound-Assault\Addons\dsg_assault.pbo",
                         "$dist\@DSG-Compound-Assault\Addons\dsg_sirocco.pbo",
                         "$dist\mpmissions\dayzOffline.Sirocco\arena.json")) {
        if (Test-Path -LiteralPath $path -PathType Leaf) {
            Get-Item -LiteralPath $path | Select-Object FullName, Length, @{n='Version';e={$_.VersionInfo.FileVersion}}
        } else { Write-Warning "Missing $path" }
    }
    return
}
if ($Action -eq 'Logs') {
    $out = Join-Path $root ("logs-" + (Get-Date -Format yyyyMMdd-HHmmss))
    New-Item -ItemType Directory -Path $out | Out-Null
    $logs = Get-ChildItem -LiteralPath $profile -File | Where-Object Extension -In '.RPT','.log','.ADM'
    if (!$logs) { throw "No logs in $profile" }
    $logs | Copy-Item -Destination $out
    $logs | Select-String -Pattern '\[DSG\]|SCRIPT.*\(E\)|Cannot open|Cannot load|No entry|Error compiling' |
        ForEach-Object Line
    Write-Output "Collected privately in $out. Redact identifiers before sharing."
    return
}
if ($Action -eq 'Stop') {
    $run = Get-Content -Raw -LiteralPath $state | ConvertFrom-Json
    $proc = Get-Process -Id $run.pid
    if ($proc.Path -ne $run.path -or $proc.Name -ne 'DayZServer_x64' -or
        $proc.StartTime.ToUniversalTime().Ticks.ToString() -ne $run.ticks) {
        throw 'Process identity changed. Refusing to stop it.'
    }
    Stop-Process -InputObject $proc
    $proc.WaitForExit()
    return
}
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing $exe. Specify -ServerRoot." }
if (Test-Path -LiteralPath $state) {
    $previous = Get-Content -Raw -LiteralPath $state | ConvertFrom-Json
    if (Get-Process -Id $previous.pid -ErrorAction SilentlyContinue) { throw 'Previous server process still present.' }
}
$source = Join-Path $dist 'mpmissions\dayzOffline.Sirocco'
$mission = Join-Path $ServerRoot 'mpmissions\dayzOffline.Sirocco'
if (!(Test-Path -LiteralPath "$source\init.c")) { throw 'Run python build.py first.' }
if (!(Test-Path -LiteralPath $mission)) {
    New-Item -ItemType Directory -Path $mission | Out-Null
    foreach ($name in 'init.c','assault.json','arena.json','cfgeffectarea.json','cfgundergroundtriggers.json') {
        Copy-Item -LiteralPath (Join-Path $source $name) -Destination $mission
    }
} elseif ((Get-FileHash -LiteralPath "$mission\init.c").Hash -ne (Get-FileHash -LiteralPath "$source\init.c").Hash) {
    throw "Existing mission has different init.c. Preserve edits and reconcile $mission first."
} else {
    Write-Output "Using existing mission files in $mission. Generated changes are not copied over edits."
}
& $python (Join-Path $PSScriptRoot 'build.py') --check-config (Join-Path $mission 'assault.json')
if ($LASTEXITCODE -ne 0) { throw 'Config validation failed.' }
New-Item -ItemType Directory -Force -Path $profile | Out-Null
$arguments = @('-ip=127.0.0.1','-port=2402','-dologs','-adminlog',
    ('"-config=' + $dist + '\serverDZ.cfg"'), ('"-profiles=' + $profile + '"'),
    ('"-mod=' + $dist + '\@DSG-Compound-Assault"'))
$proc = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $ServerRoot -PassThru -WindowStyle Hidden
@{pid=$proc.Id; path=$proc.Path; ticks=$proc.StartTime.ToUniversalTime().Ticks.ToString()} |
    ConvertTo-Json | Set-Content -LiteralPath $state
Write-Output "Started local process $($proc.Id). Check local.ps1 Logs for actual world load."
