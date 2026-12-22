param([string]$Python, [switch]$HostOnly, [switch]$RebuildChinese,
      [string]$SdkRoot=$env:WCH_SDK_ROOT, [switch]$Release, [switch]$RebuildLanguages)
$ErrorActionPreference='Stop'
$previousSdk=$env:WCH_SDK_ROOT
$previousPath=$env:PYTHONPATH
Push-Location -LiteralPath $PSScriptRoot
try {
    if ($Release -and $HostOnly) { throw 'A release requires a full build.' }
    if ($Release -and !$SdkRoot) { throw 'Use -SdkRoot to build a release with all graphics providers.' }
    foreach ($folder in 'build','bin') {
        if (-not (Test-Path -LiteralPath $folder)) { New-Item -Path $folder -ItemType Directory | Out-Null }
    }
    if (-not $Python) {
        if (Test-Path -LiteralPath '.venv\Scripts\python.exe') { $Python='.venv\Scripts\python.exe' }
        elseif (Get-Command py -ErrorAction SilentlyContinue) { $Python='py' }
        else { $Python='python' }
    }
    $env:WCH_SDK_ROOT=if ($SdkRoot) { (Resolve-Path -LiteralPath $SdkRoot).Path } else { $null }
    if (Test-Path -LiteralPath 'deps') {
        $env:PYTHONPATH=(Join-Path $PSScriptRoot 'deps') + [IO.Path]::PathSeparator + $previousPath
    }
    & $Python -B -c "import sys; sys.exit(0 if sys.version_info >= (3, 10) else 1)"
    if ($LASTEXITCODE -ne 0) { throw 'Python 3.10 or later is required. Use -Python to set the interpreter.' }
    if ($RebuildChinese -or $RebuildLanguages) {
        $languageArgs = @()
        if (!$RebuildLanguages) { $languageArgs += '--chinese-only' }
        & $Python -B tools\localize.py @languageArgs
        if ($LASTEXITCODE -ne 0) { throw 'Language pack generation failed' }
    }
    if ($Release) {
        & $Python -B tools\localize.py --check
        if ($LASTEXITCODE -ne 0) { throw 'Release language pack validation failed' }
    }
    if (-not $HostOnly) {
        & $Python -B -c "import elftools"
        if ($LASTEXITCODE -ne 0) { throw 'Install the dependencies from requirements.txt. See README.md.' }
        & $Python -B tools\lift.py
        if ($LASTEXITCODE -ne 0) { throw 'Static translation failed' }
    } elseif (!(Test-Path build\image.delta) -or !(Test-Path build\game.obj) -or
              !(Test-Path build\imports.h) -or !(Select-String -Quiet -SimpleMatch 'languageCapacity' build\imports.h)) {
        throw 'Run a full build first.'
    }
    & $Python -B tools\runtime_assets.py
    if ($LASTEXITCODE -ne 0) { throw 'Runtime resources failed' }
    if ((Get-FileHash third_party\stb_vorbis.c).Hash -ne '97A8FEBC738E6A29FAFC8D8BC557C7F17AD3DB7BA6544485F59395CC6008B764') {
        throw 'Unexpected stb_vorbis.c revision'
    }
    & .\compile.cmd
    if ($LASTEXITCODE -ne 0) { throw 'x64 compilation failed' }
    $packageArgs = @()
    if ($Release) { $packageArgs += '--release' }
    & $Python -B tools\package.py @packageArgs
    if ($LASTEXITCODE -ne 0) { throw 'Deployment failed' }
    Get-FileHash -LiteralPath bin\GangstarWCH.exe
} finally {
    $env:WCH_SDK_ROOT=$previousSdk
    $env:PYTHONPATH=$previousPath
    Pop-Location
}
