@echo off
setlocal
pushd "%~dp0.."
if not defined BLENDER_EXE for %%B in (blender.exe) do set "BLENDER_EXE=%%~$PATH:B"
if not defined BLENDER_EXE for /d %%B in ("%LOCALAPPDATA%\Programs\Blender Foundation\blender-*") do if exist "%%B\blender.exe" set "BLENDER_EXE=%%B\blender.exe"
if not defined BLENDER_EXE for /d %%B in ("%ProgramFiles%\Blender Foundation\Blender *") do if exist "%%B\blender.exe" set "BLENDER_EXE=%%B\blender.exe"
if not exist "%BLENDER_EXE%" (
    echo Set BLENDER_EXE to blender.exe or add Blender to PATH.
    exit /b 1
)
if not defined VSCMD_VER (
    for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%V\VC\Auxiliary\Build\vcvars64.bat"
)
if not exist Saved\Tests mkdir Saved\Tests
"%BLENDER_EXE%" --background --factory-startup --threads 5 --python-exit-code 1 --python Tools\measure_world.py || exit /b 1
cl /nologo /EHsc /std:c++20 /utf-8 /W4 /O2 /Fe:Saved\Tests\ClearanceTests.exe /Fo:Saved\Tests\ClearanceTests.obj Tests\ClearanceTests.cpp || exit /b 1
Saved\Tests\ClearanceTests.exe %*
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
