$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $run='af-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    function Invoke-FilteringReplay([string]$name,[string[]]$levels,[string[]]$options) {
        $tag="$run-$name"
        $params=@('--tag',$tag,'--profile',$tag,'--offscreen','--step','--mute','--trace',
                  '--fps','30','--frames','597','--script','../tests/soak.txt',
                  '--capture','595','--capture','596') + $options
        $job=Start-Process -FilePath .\build\GangstarWCH.exe -ArgumentList $params -WindowStyle Hidden -Wait -PassThru
        if ($job.ExitCode -ne 0) { throw "Replay failed. See build\$tag.log" }
        $rows=Import-Csv -LiteralPath "build\$tag-gl.csv" | Where-Object operation -eq 'drawAnisotropy'
        $hud=$rows | Where-Object arg1 -eq '0x1' | Select-Object -ExpandProperty arg0
        $scene=$rows | Where-Object arg1 -eq '0x0' | Select-Object -ExpandProperty arg0
        if (($hud -join ',') -ne '0x1' -or ($scene -join ',') -ne ($levels -join ',')) {
            throw "Unexpected filtering in $tag. Scene $scene, HUD $hud"
        }
    }

    # Switch through the menu API with the same textures and GPU descriptors in flight.
    # -4 events use the X column for the level. A second script adds to the input timeline.
    @('588 -4 0 2 0','590 -4 0 4 0','592 -4 0 8 0','595 -4 0 1 0','596 -4 0 16 0') |
        Set-Content -LiteralPath "build\$run.txt" -Encoding ascii
    Invoke-FilteringReplay 'default' @('0x1','0x10') @()
    Invoke-FilteringReplay 'off' @('0x1') @('--af','off')
    Invoke-FilteringReplay 'live' @('0x1','0x2','0x4','0x8','0x10') @('--af','off','--script',"$run.txt")

    foreach ($frame in 595,596) {
        $on=(Get-FileHash -LiteralPath "build\$run-default-$frame.bmp").Hash
        $off=(Get-FileHash -LiteralPath "build\$run-off-$frame.bmp").Hash
        $live=(Get-FileHash -LiteralPath "build\$run-live-$frame.bmp").Hash
        $expected=if ($frame -eq 595) { $off } else { $on }
        if ($on -eq $off -or $live -ne $expected) { throw "AF image mismatch at frame $frame" }
    }
    Write-Output "AF passed. All levels, HUD isolation and live off/16x frame matches verified in build\$run*"
} finally {
    Pop-Location
}
