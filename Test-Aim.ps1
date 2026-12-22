param([ValidateSet(30,60)][int]$Fps=60)
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $run='aim-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    $scale=[int]($Fps/30)
    $step=8/$scale
    $frames=1220*$scale
    # Walk up to the parked car, aim at it, pan across the sidewalk,
    # then sweep back while holding attack. Use the same speed at both rates.
    $events=@(
        Get-Content tests\drive.txt -TotalCount 10 | ForEach-Object {
            if ($_ -match '^(\d+)( .+)$') { "$([int]$Matches[1]*$scale)$($Matches[2])" }
        }
        "$(485*$scale) -1 1 87 0"
        "$(720*$scale) -1 0 87 0"
        "$(740*$scale) -1 1 2 0"
        for ($i=760*$scale; $i -lt 921*$scale; ++$i) { "$i -2 2 $step 0" }
        "$(924*$scale) -1 1 1 0"
        for ($i=930*$scale; $i -lt 1091*$scale; ++$i) { "$i -2 2 -$step 0" }
        "$(1094*$scale) -1 0 1 0"
        "$(1100*$scale) -1 0 2 0"
        # Raise the view and pan left across the building, then across a
        # parked SUV with more distant traffic and pedestrians behind it.
        "$(1120*$scale) -1 1 2 0"
        "$(1130*$scale) -2 2 0 -92"
        for ($i=1140*$scale; $i -lt 1195*$scale; ++$i) { "$i -2 2 $(-2*$step) 0" }
        "$(1200*$scale) -1 0 2 0"
    )
    $events | Set-Content -LiteralPath "build\$run.txt" -Encoding ascii
    $options=@('--tag',$run,'--profile',$run,'--mute','--offscreen','--step',
               '--fps',$Fps,'--frames',$frames,'--script',"$run.txt")
    $job=Start-Process -FilePath .\build\GangstarWCH.exe -ArgumentList $options -WindowStyle Hidden -Wait -PassThru
    if ($job.ExitCode -ne 0) { throw "Replay failed. See build\$run.log" }
    $rows=Import-Csv -LiteralPath "build\$run.csv"
    if ($rows.Count -ne $frames -or [int]$rows[740*$scale].player_target -eq 0) {
        throw 'Replay did not acquire the initial target'
    }
    $targets=@{}
    for ($i=740*$scale; $i -lt $frames; ++$i) {
        $row=$rows[$i]
        if ($row.camera_mode -ne '0') { throw "Unexpected camera at frame $i" }
        $dx=0
        if ($i -ge 760*$scale -and $i -lt 921*$scale) { $dx=$step }
        if ($i -ge 930*$scale -and $i -lt 1091*$scale) { $dx=-$step }
        if ($i -ge 1140*$scale -and $i -lt 1195*$scale) { $dx=-2*$step }
        $delta=[double]$row.view_yaw-[double]$rows[$i-1].view_yaw
        $errorRad=[math]::IEEERemainder($delta+$dx*.00135,2*[math]::PI)
        if ([math]::Abs($errorRad) -gt .0005) { throw "Yaw jumped or stalled at frame $i" }
        if ($row.player_target -ne '0') {
            if (($i -ge 1100*$scale -and $i -lt 1120*$scale) -or $i -ge 1200*$scale) {
                throw "Target remained after release at frame $i"
            }
            if ($i -ge 1160*$scale -and $i -le 1166*$scale) {
                throw "Locked through the building at frame $i"
            }
            if ($i -lt 1100*$scale) { $targets[$row.player_target]=$true }
        }
    }
    # The SUV starts near the centre. As the view pans, a farther target
    # gets closer to the centre while the SUV remains inside the aim area.
    $near=$rows[1182*$scale].player_target
    if ($near -eq '0' -or $near -eq $rows[1172*$scale].player_target) {
        throw 'Replay did not switch to the nearer parked vehicle'
    }
    for ($i=1182*$scale; $i -le 1186*$scale; ++$i) {
        if ($rows[$i].player_target -ne $near) { throw "Lost nearer vehicle at frame $i" }
    }
    if ($targets.Count -lt 2) { throw 'Replay did not switch targets' }
    Write-Output "$Fps FPS aim passed with $($targets.Count) targets in the first sweep. Occlusion and nearest-target checks passed. See build\$run.csv"
} finally {
    Pop-Location
}
