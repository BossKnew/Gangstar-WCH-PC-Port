param([switch]$DebugLayer,[switch]$AllPairs)
# Run the real SDKs on the current adapter. All replay data stays under build.
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $run='advanced-'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff')
    function New-AdvancedClick([int]$tick,[int]$x,[int]$y){
        "$tick 0 1 $x $y"
        "$($tick+3) 0 0 $x $y"
    }
    function Invoke-AdvancedReplay($name,$events,$limit,$shots,$values){
        $tag="$run-$name"
        $profile=New-Item -ItemType Directory -Path "build/tests/$tag"
        @('[PC]','Width=1920')+$values | Set-Content -LiteralPath "$($profile.FullName)/pc-settings.ini" -Encoding ascii
        $events | Set-Content -LiteralPath "build/$tag.txt" -Encoding ascii
        $params=@('--hidden','--step','--fps','30','--mute','--trace','--profile',$tag,
            '--frames',"$limit",'--script',"$tag.txt",'--tag',$tag)
        if($DebugLayer){$params+='--d3d-debug'}
        foreach($shot in $shots){$params+=@('--capture',"$shot")}
        $p=Start-Process -FilePath .\build\GangstarWCH.exe -WindowStyle Hidden -ArgumentList $params -PassThru -Wait
        $log=Get-Content -LiteralPath "build/$tag.log" -Raw
        if($p.ExitCode -ne 0 -or $log -notmatch "complete frames=$limit .*unsupported=0" -or
           $log -notmatch "DXGI S_OK=$limit " -or $log -match 'Disabled (SR|FG) backend|FATAL|fallback=[1-9]|D3D debug severity=[01]'){
            throw "See build/$tag.log"
        }
        foreach($shot in $shots){
            $data=[IO.File]::ReadAllBytes((Resolve-Path "build/$tag-$shot.bmp").Path)
            if([BitConverter]::ToInt32($data,18) -ne 1920 -or [BitConverter]::ToInt32($data,22) -ne -1080){
                throw "Unexpected output extent on $tag frame $shot"
            }
        }
        return $log
    }
    $events=@(
        Get-Content tests/chinese-menu.txt | Select-Object -First 12
        New-AdvancedClick 300 120 455
        New-AdvancedClick 328 844 258 # locked quality
        New-AdvancedClick 340 484 465 # locked multiplier
        New-AdvancedClick 360 844 155
        New-AdvancedClick 388 844 258
        New-AdvancedClick 410 844 365
        New-AdvancedClick 430 844 465
        New-AdvancedClick 452 120 380
        New-AdvancedClick 475 844 155 # locked AA when SR is supported
        New-AdvancedClick 494 484 155
        New-AdvancedClick 515 120 451
        New-AdvancedClick 541 484 155
        New-AdvancedClick 560 484 365
        New-AdvancedClick 580 120 380
        New-AdvancedClick 600 844 155 # restored SMAA
    )
    $menu=Invoke-AdvancedReplay menu $events 620 @(286,320,443,502,593) @()
    if($menu -notmatch 'SDK support SR DLSS=(\d) FSR3=(\d) XeSS=(\d) FG max DLSS=(\d) FSR3=(\d) XeSS=(\d)'){
        throw "Missing SDK capability log in $run-menu"
    }
    $sr=@(0)+@(1..3 | Where-Object {[int]$Matches[$_] -gt 0})
    $fg=@(0)+@(1..3 | Where-Object {[int]$Matches[($_+3)] -ge 2})
    $max=@(0,[int]$Matches[4],[int]$Matches[5],[int]$Matches[6])
    if($menu -notmatch 'PC page Advanced' -or $menu -match '\[(331|343)\] PC option' -or
       $menu -notmatch '\[603\] PC option SMAA=0'){throw "Dependent rows failed on $run-menu"}
    if($sr.Count -gt 1 -and ($menu -notmatch "PC option SuperResolution=$($sr[1])" -or
       $menu -notmatch 'PC option UpscaleQuality=0' -or $menu -match '\[(478|497)\] PC option SMAA')){
        throw "AA was not locked and restored on $run-menu"
    }
    if($fg.Count -gt 1 -and ($menu -notmatch "PC option FrameGeneration=$($fg[1])" -or
       ($max[$fg[1]] -eq 2 -and $menu -match 'PC option FrameMultiplier='))){
        throw "FG multiplier was not constrained on $run-menu"
    }
    Write-Output "Passed $run-menu. SR IDs $sr, FG IDs $fg, maximum factors $max"
    $drive=Get-Content tests/drive.txt
    function Test-VendorPair([int]$s,[int]$q,[int]$g,[int]$mult){
        $name="sr$s-q$q-fg$g-x$mult"
        $log=Invoke-AdvancedReplay $name $drive 1050 @(596,1020) @("SuperResolution=$s",
            "UpscaleQuality=$q","FrameGeneration=$g","FrameMultiplier=$mult")
        # The street's final batch of billboards uses GL_FOG. If it reaches
        # the HUD pass, upscaling tests the leaves against an empty depth buffer.
        $fog=Import-Csv -LiteralPath "build/$run-$name-gl.csv" |
            Where-Object { $_.operation -eq 'drawEnabled' -and $_.arg0 -eq '0xb60' }
        if (-not $fog -or $fog.arg1 -contains '0x1') {
            throw "Expected fogged geometry only in the scene pass on $run-$name"
        }
        $factor=if($g){[math]::Min($mult,$max[$g])}else{$mult}
        if($log -notmatch "render=(\d+)x(\d+) output=1920x1080 SR=$s quality=$q FG=$g factor=$factor"){
            throw "Configuration failed on $run-$name"
        }
        $w=[int]$Matches[1];$h=[int]$Matches[2]
        $ratio=if($s){@(2.0,1.7,1.5)[$q]}else{1}
        if([Math]::Abs(1920/$w-$ratio) -gt .03 -or [Math]::Abs(1080/$h-$ratio) -gt .03){
            throw "Unexpected input size $w x $h on $run-$name"
        }
        if($log -notmatch 'Vehicle mode 1' -or
           $log -notmatch 'Temporal SR frames=(\d+) FG prepared=(\d+) generated DLSS=(\d+) FSR3=(\d+) XeSS=(\d+)'){
            throw "Missing vehicle or frame counters on $run-$name"
        }
        if(($s -and [int]$Matches[1] -lt 300) -or (!$s -and [int]$Matches[1]) -or
           ($g -and ([int]$Matches[2] -lt 300 -or [int]$Matches[($g+2)] -lt 100*($factor-1))) -or
           (!$g -and [int]$Matches[2])){throw "Incomplete SDK execution on $run-$name"}
        Write-Output "Passed $run-$name ($w x $h) $($Matches[0])"
    }
    foreach($s in $sr){
        if($s){Test-VendorPair $s ($s-1) 0 2}
        foreach($g in $fg){
            if(!$g){continue}
            if(!$s -or $AllPairs -or $s -eq $g){
                Test-VendorPair $s 2 $g 4
            }
        }
    }
    foreach($g in $fg){
        if($g -and $max[$g] -gt 2){
            for($m=2;$m -lt $max[$g];$m++){Test-VendorPair 0 1 $g $m}
        }
    }
} finally {
    Pop-Location
}
