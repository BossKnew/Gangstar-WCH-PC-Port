param([string]$Python, [ValidateSet(30,60)][int]$Fps=60)
$ErrorActionPreference='Stop'
$previousPath=$env:PYTHONPATH
Push-Location -LiteralPath $PSScriptRoot
try {
    . .\tools\python-env.ps1
    if (Test-Path -LiteralPath 'deps') {
        $env:PYTHONPATH=(Join-Path $PSScriptRoot 'deps') + [IO.Path]::PathSeparator + $previousPath
    }
    & $Python -B tools\localize.py --check
    if ($LASTEXITCODE -ne 0) { throw 'Language pack validation failed' }
    & .\compile.cmd boot
    if ($LASTEXITCODE -ne 0) { throw 'Test build failed' }
    & .\build\boot.exe --languages
    if ($LASTEXITCODE -ne 0) { throw 'Native string check failed, see build/languages.log' }
    Get-Content -LiteralPath build\languages.log -Tail 1
    if ((Get-FileHash build\GangstarWCH.exe).Hash -ne (Get-FileHash bin\GangstarWCH.exe).Hash) {
        throw 'Build and installed executable differ. Run Build.ps1.'
    }
    $run='zh-'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    $factor=[int]($Fps/30)
    function Invoke-LocalizationReplay($profile,$stage,$scriptName,$ticks,$expected) {
        $tag="$profile-$stage"
        Get-Content -LiteralPath "tests\$scriptName.txt" | ForEach-Object {
            if ($_ -match '^(\d+)(\s+.+)$') { "$([int]$Matches[1]*$factor)$($Matches[2])" }
        } | Set-Content -LiteralPath "build\$tag.txt" -Encoding ascii
        $limit=($ticks[-1]+4)*$factor
        $options=@('--profile',$profile,'--tag',$tag,'--mute','--trace','--step','--offscreen',
                   '--fps',"$Fps",'--frames',"$limit",'--script',"$tag.txt")
        foreach ($tick in $ticks) { $options+=@('--capture',"$($tick*$factor)") }
        $job=Start-Process -FilePath .\build\GangstarWCH.exe -ArgumentList $options -PassThru -WindowStyle Hidden -Wait
        $log=Get-Content -LiteralPath "build\$tag.log" -Raw
        if ($job.ExitCode -ne 0 -or $log -notmatch "complete frames=$limit .*unsupported=0") {
            throw "Replay failed. See build\$tag.log"
        }
        if ($log -notmatch 'Font atlas 8192x2048 scale=4x rebuild=1 glyphs=[1-9]\d* strokes=[1-9]' -or
            $log -match 'fallback=[1-9]') { throw "Missing high-resolution text or outline in build\$tag.log" }
        foreach ($name in $expected) {
            if (-not $log.Contains("file rb $name ok")) { throw "Did not load $name on $tag" }
        }
        if ($stage -eq 'game' -and -not $log.Contains('Vehicle mode 1')) { throw "Did not reach driving on $tag" }
        if ($stage -eq 'switch') {
            # Reopening font01 is essential even though SC and TC share its filename.
            $reloads=[regex]::Matches($log,'font region zh-(?:CN|TW)') | ForEach-Object { $_.Value.Substring(15) }
            if (($reloads -join ',') -notmatch 'TW,CN,TW,CN' -or $reloads[-1] -ne 'TW') {
                throw "Regional font cache was not reset on $tag"
            }
        }
        foreach ($tick in $ticks) {
            if (-not (Test-Path -LiteralPath "build\$tag-$($tick*$factor).bmp")) { throw "Missing capture $tick" }
        }
        Write-Output "Passed $tag ($Fps FPS). Screenshots in build\$tag-*.bmp"
    }
    foreach ($ext in 'chinese','taiwan') {
        $profile="$run-$ext"
        Invoke-LocalizationReplay $profile menu "$ext-menu" @(253,289,340) @("menu.$ext")
        Invoke-LocalizationReplay $profile game chinese-game @(60,106,440,555,661,840,1325,1545,1670) @(
            "init.$ext","menu.$ext","ch2.$ext","global.$ext","global.$ext.tutorialcontent.glyph"
        )
        & $Python tools\check_font_pixels.py "build\$profile-menu-$($factor*289).bmp" "build\$profile-game-$($factor*555).bmp"
        if ($LASTEXITCODE -ne 0) { throw "Rendered font check failed on $profile" }
    }
    Invoke-LocalizationReplay $run switch chinese-switch @(289,370,451,531,673,771,827) @(
        'menu.taiwan','menu.chinese','menu.english','menu.japanese','font02.ttf'
    )
} finally {
    $env:PYTHONPATH=$previousPath
    Pop-Location
}
