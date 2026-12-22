param(
    [string]$Python, [switch]$Trace, [switch]$Extended, [switch]$Stationary,
    [ValidateSet(30,60)][int]$Fps=60,
    [ValidateRange(1,12)][float]$DrawDistance=6,
    [ValidateRange(1,4)][float]$Traffic=2,
    [ValidateRange(1,4)][float]$Pedestrians=2,
    [ValidateSet('off','light','medium','strong')][string]$Haze='light'
)
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    . .\tools\python-env.ps1
    if ($Stationary -and $Extended) { throw 'Choose either -Stationary or -Extended.' }
    $run = 'trial-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    # Existing input files and checkpoints use the original 30 Hz timeline.
    $scale = [int]($Fps / 30)
    $start = 470 * $scale
    $frames = if ($Extended) { 5870 * $scale } else { 2720 * $scale }
    $scriptFile = if ($Extended) { 'tests/extended.txt' } else { 'tests/soak.txt' }
    if ($Stationary) {
        $frames = 2270 * $scale
        $scriptFile = 'tests/density.txt'
    }
    Get-Content -LiteralPath $scriptFile | ForEach-Object {
        if ($_ -match '^(\d+)(\s+.+)$') { "$([int]$Matches[1] * $scale)$($Matches[2])" }
    } | Set-Content -LiteralPath "build\$run.txt" -Encoding ascii
    $options = @('--tag',$run,'--profile',$run,'--mute','--frames',"$frames",'--script',"$run.txt")
    # Exercise the shipping default at 60, with an explicit 30 FPS control.
    if ($Fps -eq 30) { $options += @('--fps','30') }
    if ($PSBoundParameters.ContainsKey('DrawDistance')) {
        $options += @('--draw-distance',$DrawDistance.ToString([cultureinfo]::InvariantCulture))
    }
    if ($PSBoundParameters.ContainsKey('Haze')) { $options += @('--haze',$Haze.ToLowerInvariant()) }
    foreach ($name in 'Traffic','Pedestrians') {
        if ($PSBoundParameters.ContainsKey($name)) {
            $options += @("--$($name.ToLowerInvariant())",$PSBoundParameters[$name].ToString([cultureinfo]::InvariantCulture))
        }
    }
    if ($Trace) {
        $options += @('--step','--offscreen','--trace')
        $shots = if ($Stationary) { 106,596,1240,2080 } else { 106,596,1240,2695 }
        foreach ($shot in $shots) { $options += @('--capture',"$($shot * $scale)") }
    } else {
        $options += '--hidden'
    }
    $job = Start-Process -FilePath .\build\GangstarWCH.exe -ArgumentList $options -PassThru -WindowStyle Hidden -Wait
    Get-Content -LiteralPath "build\$run.log" -Tail 6
    if ($job.ExitCode -ne 0) { throw "Exit $($job.ExitCode)" }
    $aa = Select-String -LiteralPath "build\$run.log" -Pattern 'SMAA 1x applied frames=(\d+)'
    if (-not $aa -or [int]$aa.Matches[0].Groups[1].Value -lt ($frames - $start)) {
        throw "Default SMAA 1x did not cover the gameplay run. See build\$run.log"
    }
    $distance = Select-String -LiteralPath "build\$run.log" -Pattern 'Draw distance scale=([\d.]+) applied frames=(\d+)'
    if (-not $distance) { throw "Missing drawing distance log in build\$run.log" }
    $values = $distance.Matches[0].Groups
    $actual = [float]::Parse($values[1].Value,[cultureinfo]::InvariantCulture)
    $applied = [int]$values[2].Value
    if ($actual -ne $DrawDistance -or ($actual -eq 1 -and $applied -ne 0) -or
        ($actual -gt 1 -and $applied -lt ($frames - $start))) {
        throw "Unexpected draw distance or coverage. See build\$run.log"
    }
    $preset = if ($DrawDistance -eq 1) { 'off' } else { $Haze.ToLowerInvariant() }
    $percent = @{off=0;light=79;medium=87;strong=94}[$preset]
    $onset = if ($preset -eq 'off') { 0 } else { 4000 }
    $setting = 'Distance haze 0.{0:00} preset={1} start={2} ' -f $percent,$preset,$onset
    if (-not (Select-String -LiteralPath "build\$run.log" -SimpleMatch $setting -Quiet)) {
        throw "Unexpected haze level. See build\$run.log"
    }
    if ($Trace) {
        $hazeDraws = @(Select-String -LiteralPath "build\$run-gl.csv" -Pattern '^drawHaze,' | ForEach-Object Line)
        $prefix = 'drawHaze,0x{0:x},0x' -f $percent
        if (($percent -eq 0 -and $hazeDraws.Count) -or
            ($percent -gt 0 -and (-not ($hazeDraws -like "${prefix}0,*") -or -not ($hazeDraws -like "${prefix}1,*")))) {
            throw "Unexpected geometry or sky haze. See build\$run-gl.csv"
        }
    }
    $mode = if ($Trace) { 'step' } else { 'live' }
    $route = if ($Stationary) { 'stationary' } else { 'route' }
    & $Python tools\check_run.py $run $frames $Fps $mode $route $Traffic.ToString([cultureinfo]::InvariantCulture) $Pedestrians.ToString([cultureinfo]::InvariantCulture)
    if ($LASTEXITCODE -ne 0) { throw "Incomplete benchmark. See build\$run.log" }
    if (-not $Trace) {
        & $Python tools\measure.py $run 1: "${start}:$frames"
        if ($LASTEXITCODE -ne 0) { throw "Frame analysis failed" }
    }
    Write-Output "Logs in build\$run*"
} finally {
    Pop-Location
}
