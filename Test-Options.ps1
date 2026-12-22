$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $run='options-'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    function New-OptionClick([int]$tick,[int]$x,[int]$y) {
        "$tick 0 1 $x $y"
        "$($tick+3) 0 0 $x $y"
    }
    function Invoke-OptionReplay($stage,$profile,$events,$limit,$shots,$expected,$extra) {
        $tag="$run-$stage"
        $events | Set-Content -LiteralPath "build\$tag.txt" -Encoding ascii
        $params=@('--tag',$tag,'--profile',$profile,'--mute','--step','--trace',
                  '--frames',"$limit",'--script',"$tag.txt") + $extra
        foreach ($tick in $shots.Keys) { $params+=@('--capture',"$tick") }
        $job=Start-Process -FilePath .\build\GangstarWCH.exe -ArgumentList $params -WindowStyle Hidden -Wait -PassThru
        $log=Get-Content "build\$tag.log" -Raw
        if ($job.ExitCode -ne 0 -or $log -notmatch "complete frames=$limit .*unsupported=0") {
            throw "Replay failed. See build\$tag.log"
        }
        foreach ($line in $expected) {
            if (-not $log.Contains($line)) { throw "Missing $line in build\$tag.log" }
        }
        if ($stage -eq 'menu') {
            # The original title stays cached across the four resolution presets.
            $scales=[regex]::Matches($log,'Font atlas (\d+)x(\d+) scale=(\d+)x rebuild=1') |
                ForEach-Object { $_.Groups[3].Value } | Select-Object -Unique
            if (($scales -join ',') -ne '4,6,2,3' -or $log -match 'fallback=[1-9]') {
                throw "Font atlas did not follow the resolution changes in build\$tag.log"
            }
        }
        foreach ($tick in $shots.Keys) {
            $file=[IO.File]::OpenRead((Resolve-Path "build\$tag-$tick.bmp").Path)
            try {
                $file.Position=18
                $reader=[IO.BinaryReader]::new($file)
                $width=$reader.ReadInt32()
                $height=-$reader.ReadInt32()
                if ($width -ne $shots[$tick] -or ($height * 16) -ne ($width * 9)) {
                    throw "Unexpected size $width x $height at $tag-$tick"
                }
            } finally { $file.Dispose() }
        }
        Write-Output "Passed $tag"
    }
    $openOptions=@(
        New-OptionClick 68 500 310
        New-OptionClick 119 244 410
    )
    # Exercise both pages, the real flip chain and F11. The step clock stays at 30 Hz.
    $events=$openOptions + @(
        New-OptionClick 175 120 225
        New-OptionClick 200 844 165
        New-OptionClick 220 120 300
        New-OptionClick 241 844 155
        New-OptionClick 260 844 155
        New-OptionClick 280 844 155
        New-OptionClick 300 844 258
        New-OptionClick 320 844 364
        New-OptionClick 340 844 466
        '362 -1 1 122 0'
        '365 -1 0 122 0'
        New-OptionClick 380 120 380
        New-OptionClick 400 484 155
        New-OptionClick 420 844 258
        New-OptionClick 440 844 365
        New-OptionClick 460 484 467
        New-OptionClick 480 120 300
        New-OptionClick 500 844 364
        New-OptionClick 520 484 466
        New-OptionClick 540 100 555
    )
    Invoke-OptionReplay menu $run $events 565 @{191=2560;253=3840;272=1280;350=1920;472=1920;534=1920} @(
        'Tutorial hints=0','PC option FPS=60','PC option FPS=30','Window borderless=1','Window borderless=0',
        'PC option SMAA=0','PC option Anisotropy=1','PC option DrawDistance=1',
        'Density traffic=1 pedestrians=1 caps=5/8 shared=21','DXGI S_OK=565'
    ) @('--hidden','--fps','30')
    # Reuse only the display/graphics choices. Each playthrough gets a fresh game save.
    foreach ($stage in 'stock','baseline','pause') {
        $dir=New-Item -ItemType Directory -Path "build\tests\$run-$stage"
        Copy-Item -LiteralPath "build\tests\$run\pc-settings.ini" -Destination $dir.FullName
    }
    Invoke-OptionReplay stock "$run-stock" (Get-Content tests\density.txt) 940 @{596=1920} @(
        'D3D12 scene AF=1x','Density traffic=1 pedestrians=1 caps=5/8 shared=21',
        'Draw distance scale=1 applied frames=0','Distance haze 0.00'
    ) @('--offscreen')
    # The reference replay omits extra reserves. They must stay idle at 1x.
    Invoke-OptionReplay baseline "$run-baseline" (Get-Content tests\density.txt) 940 @{596=1920} @(
        'Spawn pool original=51 planned=51','Density traffic=1 pedestrians=1 caps=5/8 shared=21'
    ) @('--offscreen','--traffic','1','--pedestrians','1','--draw-distance','1','--af','off')
    $baseline=Import-Csv "build\$run-baseline.csv"
    $stock=Import-Csv "build\$run-stock.csv"
    if ((Compare-Object $baseline $stock -Property frame,traffic,pedestrians,scene_triangles) -or
        (Get-FileHash "build\$run-stock-596.bmp").Hash -ne (Get-FileHash "build\$run-baseline-596.bmp").Hash) {
        throw 'The Original menu presets differ from the baseline replay'
    }
    $stock=$stock | Select-Object -Last 240
    if (($stock | Where-Object { [int]$_.traffic -gt 5 -or [int]$_.pedestrians -gt 8 }) -or
        -not ($stock | Where-Object { [int]$_.traffic -gt 0 -and [int]$_.pedestrians -gt 0 })) {
        throw 'Unexpected stock NPC counts'
    }
    $state=Import-Csv "build\$run-stock-gl.csv"
    $af=$state | Where-Object operation -eq drawAnisotropy | Select-Object -ExpandProperty arg0 -Unique
    $fog=$state | Where-Object { $_.operation -eq 'drawFogRange' -and $_.arg0 -eq '0x1388' } | Select-Object -ExpandProperty arg1 -Unique
    if (($af -join ',') -ne '0x1' -or ($fog -join ',') -ne '0x6d60') {
        throw 'Stock filtering or fog differs from the original ES state'
    }
    $events=$openOptions + @(
        New-OptionClick 175 120 225
        New-OptionClick 199 120 300
        New-OptionClick 225 120 380
        New-OptionClick 250 844 155
        New-OptionClick 271 844 258
        New-OptionClick 290 120 300
        New-OptionClick 310 484 155
    )
    Invoke-OptionReplay reload $run $events 345 @{185=1920;215=1920;240=1920;282=1920;336=1280} @(
        'PC display 1920x1080 vsync=1 fullscreen=1 fps=30','Window borderless=1',
        'SMAA 1x disabled','D3D12 scene AF=1x','Density traffic=1 pedestrians=1',
        'Draw distance scale=1','PC option SMAA=1','PC option Anisotropy=4',
        'D3D12 resize render=1280x720','DXGI S_OK=345'
    ) @('--hidden')
    # Change both population caps while a world is loaded and an existing hint is open.
    $events=@(
        Get-Content tests\density.txt
        '550 -1 1 9 0'
        '553 -1 0 9 0'
        New-OptionClick 630 520 558
        New-OptionClick 666 140 380
        New-OptionClick 687 844 465
        New-OptionClick 699 844 465
        New-OptionClick 711 844 465
        New-OptionClick 724 485 363
        New-OptionClick 737 485 363
        New-OptionClick 750 485 258
        New-OptionClick 763 485 258
        New-OptionClick 782 118 300
        New-OptionClick 806 484 156
        New-OptionClick 843 140 223
        New-OptionClick 864 484 165
        New-OptionClick 887 100 558
        New-OptionClick 927 96 555
    )
    Invoke-OptionReplay pause "$run-pause" $events 1600 @{769=1920;878=1280;1480=1280} @(
        'Density traffic=1 pedestrians=1 caps=5/8 shared=21','Density traffic=2 pedestrians=2 caps=10/16',
        'Density traffic=3 pedestrians=3 caps=15/24','Density traffic=4 pedestrians=4 caps=20/32',
        'Draw distance scale=4','Tutorial hints=0','Dismissed active tutorial'
    ) @('--offscreen','--fps','30')
    $live=Import-Csv "build\$run-pause.csv" | Select-Object -Last 240
    if (-not ($live | Where-Object { [int]$_.traffic -gt 10 -and [int]$_.pedestrians -gt 16 })) {
        throw 'NPC counts did not exceed the old caps after resume'
    }
    $trace=Get-Content "build\$run-pause-gl.csv" -Raw
    if ($trace -notmatch 'drawAnisotropy,0x8,0x0,' -or $trace -notmatch 'drawFogRange,0x1388,0x101d0,') {
        throw 'Missing 8x filtering or 4x distance in resumed world'
    }
} finally {
    Pop-Location
}
