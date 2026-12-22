@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir (
  for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%V\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if not defined VCToolsInstallDir exit /b 1
if errorlevel 1 exit /b 1
set opts=/nologo /std:c++20 /EHsc /utf-8 /O2 /fp:precise /MT /Ibuild /Fobuild\ /DNDEBUG /DUNICODE /D_UNICODE
set "sl=%WCH_SDK_ROOT%\Streamline-SDK-v2.14.16"
set "xess=%WCH_SDK_ROOT%\XeSS-SDK-3.0.2"
set "ffx=%WCH_SDK_ROOT%\FidelityFX-SDK-2.4.0\Kits\FidelityFX"
set sdk=/D_WINDOWS
set "vendorlibs="
set "delayed="
if defined WCH_SDK_ROOT (
  set sdk=/D_WINDOWS /DWCH_WITH_SDK /I"%sl%\include" /I"%xess%\inc" /I"%ffx%"
  set vendorlibs="%xess%\lib\libxess.lib" "%xess%\lib\libxell.lib" "%xess%\lib\libxess_fg.lib" delayimp.lib
  set delayed=/delayload:libxess.dll /delayload:libxell.dll /delayload:libxess_fg.dll
)
rc /nologo /i build /fo build\runtime.res build\runtime.rc
if errorlevel 1 exit /b 1
if /i "%1"=="boot" (
  cl %opts% tests\boot.cpp build\game.obj build\runtime.res user32.lib /Febuild\boot.exe /link /incremental:no /opt:noicf
) else (
  fxc /nologo /T rootsig_1_0 /E SmaaRoot /Fh build\smaaRoot.h /Vn smaaRoot src\smaa_pass.hlsl
  if errorlevel 1 exit /b 1
  for %%S in (edges weights blend) do (
    fxc /nologo /O3 /T vs_5_1 /E %%SVS /Fh build\%%SVS.h /Vn %%SVS src\smaa_pass.hlsl
    if errorlevel 1 exit /b 1
    fxc /nologo /O3 /T ps_5_1 /E %%SPS /Fh build\%%SPS.h /Vn %%SPS src\smaa_pass.hlsl
    if errorlevel 1 exit /b 1
  )
  if not exist build\stb_vorbis.obj cl /nologo /c /O2 /MT /D_CRT_SECURE_NO_WARNINGS /DSTB_VORBIS_NO_STDIO /Fobuild\stb_vorbis.obj third_party\stb_vorbis.c
  if errorlevel 1 exit /b 1
  cl %opts% %sdk% src\main.cpp build\game.obj build\runtime.res build\stb_vorbis.obj xaudio2.lib ole32.lib mfplat.lib mfreadwrite.lib mfuuid.lib d3d12.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib winmm.lib %vendorlibs% /Febuild\GangstarWCH.exe /link %delayed% /incremental:no /opt:noicf /subsystem:windows
)
exit /b %errorlevel%
