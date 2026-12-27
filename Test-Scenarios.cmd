@echo off
setlocal
pushd "%~dp0"
if not exist Saved\Tests mkdir Saved\Tests
if not defined VSCMD_VER (
    for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%V\VC\Auxiliary\Build\vcvars64.bat"
)
cl /nologo /EHsc /std:c++20 /utf-8 /W4 /MP4 /O2 /Fe:Saved\Tests\Scenarios.exe /Fo:Saved\Tests\ Tests\Scenarios.cpp Source\RivWay\RoadSession.cpp Source\RivWay\Traffic.cpp
if not "%ERRORLEVEL%"=="0" exit /b 1
Saved\Tests\Scenarios.exe %*
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
