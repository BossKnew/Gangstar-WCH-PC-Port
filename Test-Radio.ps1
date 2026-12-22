param([ValidateSet(30,60)][int]$Fps=60)
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $run='radio-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    $scale=[int]($Fps/30)
    $events=@(
        # Approach the parked car and enter with F.
        Get-Content -LiteralPath tests\drive.txt -TotalCount 14
        # Alt, dismiss tutorial, click right and left, drag volume, switch off.
        '1095 -1 1 18 0'
        '1100 0 1 678 48'
        '1103 0 0 678 48'
        '1142 0 1 587 50'
        '1145 0 0 587 50'
        '1202 0 1 432 51'
        '1205 0 0 432 51'
        '1250 0 1 388 52'
        '1270 0 2 388 42'
        '1274 0 0 388 42'
        '1325 0 1 643 57'
        '1328 0 0 643 57'
        '1360 0 1 586 54'
        '1363 0 0 586 54'
        '1380 0 1 643 57'
        '1383 0 0 643 57'
        '1390 -1 0 18 0'
        # R, brackets, volume keys (including numpad), and E must have no effect.
        $tick=1400
        foreach ($key in 82,221,219,189,187,107,109,69) {
            "$tick -1 1 $key 0"
            "$($tick+2) -1 0 $key 0"
            $tick+=10
        }
        # Drag inward from the former handle, then open the full map with a click.
        '1490 -1 1 18 0'
        '1495 0 1 222 224'
        '1498 0 2 110 118'
        '1501 0 0 95 100'
        '1530 0 1 105 127'
        '1533 0 0 105 127'
        '1540 -1 0 18 0'
        '1570 -1 1 9 0'
        '1573 -1 0 9 0'
        # F exits. E must not re-enter the parked car.
        '1650 -1 1 70 0'
        '1653 -1 0 70 0'
        '1770 -1 1 69 0'
        '1773 -1 0 69 0'
        '1860 -1 1 69 0'
        '1863 -1 0 69 0'
    )
    $events | ForEach-Object {
        if ($_ -match '^(\d+)( .+)$') { "$([int]$Matches[1]*$scale)$($Matches[2])" }
    } | Set-Content -LiteralPath "build\$run.txt" -Encoding ascii
    $options=@('--tag',$run,'--profile',$run,'--mute','--offscreen','--step',
               '--fps',$Fps,'--frames',(1980*$scale),'--script',"$run.txt")
    foreach ($shot in 820,1150,1340,1555,1760) { $options+=@('--capture',($shot*$scale)) }
    $job=Start-Process -FilePath .\build\GangstarWCH.exe -ArgumentList $options -WindowStyle Hidden -Wait -PassThru
    if ($job.ExitCode -ne 0) { throw "Replay failed. See build\$run.log" }
    $rows=Import-Csv -LiteralPath "build\$run.csv"
    function Assert-RadioState($tick,$power,$station,$volume) {
        $row=$rows[$tick*$scale]
        if ($row.driving -ne '1' -or $row.radio_on -ne $power -or $row.radio_station -ne $station -or
            [math]::Abs([double]$row.radio_volume-$volume) -gt .001) {
            throw "Unexpected radio state at frame $($tick*$scale). See build\$run.csv"
        }
    }
    $first=$rows[1020*$scale].radio_station
    $next=$rows[1150*$scale].radio_station
    if (!$first -or !$next -or $first -eq $next) { throw 'Station did not change on click' }
    Assert-RadioState 1080 1 $first .8
    Assert-RadioState 1210 1 $first .8
    Assert-RadioState 1260 1 $first .5
    Assert-RadioState 1290 1 $first .7
    Assert-RadioState 1370 0 $first .7
    foreach ($tick in 1390,1405,1415,1425,1435,1445,1455,1465,1475,1515) {
        Assert-RadioState $tick 1 $first .7
    }
    if ($rows[1515*$scale].scene_draws -eq '0') { throw 'Dragging opened the full map' }
    if ($rows[1555*$scale].scene_draws -ne '0') { throw 'Minimap click did not open the full map' }
    if ($rows[1620*$scale].scene_draws -eq '0') { throw 'Tab did not close the full map' }
    if ($rows[1760*$scale].driving -ne '0') { throw 'F did not exit the car' }
    if ($rows[1970*$scale].driving -ne '0') { throw 'E entered the car' }
    Write-Output "$Fps FPS radio passed. Logs and HUD captures in build\$run*"
} finally {
    Pop-Location
}
