@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir (
  for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%V\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if not defined VCToolsInstallDir exit /b 1
if errorlevel 1 exit /b 1
set opts=/nologo /std:c++20 /EHsc /utf-8 /O2 /fp:precise /MT /Ibuild /Fobuild\ /DNDEBUG /DUNICODE /D_UNICODE
set "xess=%WCH_SDK_ROOT%\XeSS-SDK-3.0.2"
set sdk=/D_WINDOWS
set "vendorlibs="
set "delayed="
if defined WCH_SDK_ROOT (
  set sdk=/D_WINDOWS /DWCH_WITH_SDK /I"%xess%\inc"
  set vendorlibs="%xess%\lib\libxess.lib" delayimp.lib
  set delayed=/delayload:libxess.dll
)
rc /nologo /i build /fo build\runtime.res build\runtime.rc
if errorlevel 1 exit /b 1
fxc /nologo /T rootsig_1_0 /E SmaaRoot /Fh build\smaaRoot.h /Vn smaaRoot src\smaa_pass.hlsl
if errorlevel 1 exit /b 1
for %%S in (edges weights blend) do (
  fxc /nologo /O3 /T vs_5_1 /E %%SVS /Fh build\%%SVS.h /Vn %%SVS src\smaa_pass.hlsl
  if errorlevel 1 exit /b 1
  fxc /nologo /O3 /T ps_5_1 /E %%SPS /Fh build\%%SPS.h /Vn %%SPS src\smaa_pass.hlsl
  if errorlevel 1 exit /b 1
)
rem Build all permutations up front. Toggling visual effects never invokes a compiler.
for %%M in (0 1 2) do (
  fxc /nologo /O3 /D SURFACE=%%M /T vs_5_1 /E vsMain /Fh build\scene%%MVS.h /Vn scene%%MVS src\effects.hlsl
  if errorlevel 1 exit /b 1
  for %%P in (psMain psMotion) do (
    fxc /nologo /O3 /D SURFACE=%%M /T ps_5_1 /E %%P /Fh build\scene%%M%%P.h /Vn scene%%M%%P src\effects.hlsl
    if errorlevel 1 exit /b 1
  )
)
fxc /nologo /O3 /D SURFACE=0 /T vs_5_1 /E vsFull /Fh build\vsFull.h /Vn vsFull src\effects.hlsl
if errorlevel 1 exit /b 1
rem Opaque scene, with optional diffuse and sun receiver targets.
for %%M in (0 1) do (
  fxc /nologo /O3 /D SURFACE=%%M /D DIFFUSE=1 /T vs_5_1 /E vsMain /Fh build\scene%%MvsDiffuse.h /Vn scene%%MvsDiffuse src\effects.hlsl
  if errorlevel 1 exit /b 1
  for %%P in (psDiffuse psMotionDiffuse psReceiver psMotionReceiver psDiffuseReceiver psMotionDiffuseReceiver) do (
    fxc /nologo /O3 /D SURFACE=%%M /D DIFFUSE=1 /T ps_5_1 /E %%P /Fh build\scene%%M%%P.h /Vn scene%%M%%P src\effects.hlsl
    if errorlevel 1 exit /b 1
  )
)
for %%S in (sunVS sunActorVS) do (
  fxc /nologo /O3 /T vs_5_1 /E %%S /Fh build\%%S.h /Vn %%S src\sun_caster.hlsl
  if errorlevel 1 exit /b 1
)
fxc /nologo /O3 /T ps_5_1 /E sunCutout /Fh build\sunCutout.h /Vn sunCutout src\sun_caster.hlsl
if errorlevel 1 exit /b 1
for %%P in (sunMask sunDepth sunSplits) do (
  fxc /nologo /O3 /T ps_5_1 /E %%P /Fh build\%%P.h /Vn %%P src\sun_shadow.hlsl
  if errorlevel 1 exit /b 1
)
for %%P in (guideGI gatherGI gatherSunGI filterGI resolveGI) do (
  fxc /nologo /O3 /D SURFACE=0 /T ps_5_1 /E %%P /Fh build\%%P.h /Vn %%P src\indirect.hlsl
  if errorlevel 1 exit /b 1
)
for %%P in (psDepth psFallback unpackDepth reduceDepth gtao denoiseAO applyAO sunApply sunApplyAO testSun inspectDepth coastPS) do (
  fxc /nologo /O3 /D SURFACE=0 /T ps_5_1 /E %%P /Fh build\%%P.h /Vn %%P src\effects.hlsl
  if errorlevel 1 exit /b 1
)
if not exist build\stb_vorbis.obj cl /nologo /c /O2 /MT /D_CRT_SECURE_NO_WARNINGS /DSTB_VORBIS_NO_STDIO /Fobuild\stb_vorbis.obj third_party\stb_vorbis.c
if errorlevel 1 exit /b 1
cl %opts% %sdk% src\main.cpp build\game.obj build\runtime.res build\stb_vorbis.obj xaudio2.lib ole32.lib mfplat.lib mfreadwrite.lib mfuuid.lib d3d12.lib dxgi.lib user32.lib gdi32.lib winmm.lib %vendorlibs% /Febuild\GangstarWCH.exe /link %delayed% /incremental:no /opt:noicf /subsystem:windows
exit /b %errorlevel%
