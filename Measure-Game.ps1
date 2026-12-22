param(
    [string]$Csv = (Join-Path $PSScriptRoot 'bin\run.csv'),
    [int]$FromFrame = 1,
    [int]$EndExclusive = 0,
    [string]$Python
)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath $Csv -PathType Leaf)) {
    throw "No frame log found at $Csv. Exit the game after playing and run this again."
}
$path = (Resolve-Path -LiteralPath $Csv).Path
if ([IO.Path]::GetExtension($path) -ne '.csv') { throw 'Expected a frame CSV.' }
Push-Location -LiteralPath $PSScriptRoot
try {
    . .\tools\python-env.ps1
    $end = if ($EndExclusive) { "$EndExclusive" } else { '' }
    $range = "$FromFrame" + ':' + $end
    $json = & $Python tools\measure.py $path $range
    if ($LASTEXITCODE -ne 0) { throw 'Cannot measure these frame intervals.' }
    $data = ($json | ConvertFrom-Json).$range
    [PSCustomObject]@{
        StartFrame = $data.first
        LastFrame = $data.last
        Frames = $data.count
        Seconds = $data.seconds
        AverageFPS = $data.fps
        '1% Low FPS' = $data.low1_fps
        P99ms = $data.p99_ms
        LongestMs = $data.max_ms
        Over40ms = $data.over40
        Over50ms = $data.over50
        VehicleFrames = $data.driving_frames
        Screenshots = $data.captures
    }
} finally {
    Pop-Location
}
