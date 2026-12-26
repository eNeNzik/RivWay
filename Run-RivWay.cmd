@echo off
setlocal
pushd "%~dp0"
set "UE_ROOT="
for %%R in ("D:\Epic Games\UE_5.9" "D:\UE_5.9" "D:\Program Files\Epic Games\UE_5.9" "%ProgramFiles%\Epic Games\UE_5.9" "%USERPROFILE%\Epic Games\UE_5.9") do if exist "%%~R\Engine\Binaries\Win64\UnrealEditor.exe" set "UE_ROOT=%%~R"
if not defined UE_ROOT for /f "tokens=2,*" %%G in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul') do set "UE_ROOT=%%H"
if not "%~1"=="" if /i not "%~1"=="-RivWayChaos" set "UE_ROOT=%~f1"
if not exist "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" (
    echo Unreal Engine 5.9 not found. Drag the UE_5.9 folder onto this file to specify its location.
    goto :failed
)
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" RivWayEditor Win64 Development -Project="%~dp0RivWay.uproject" -WaitMutex -NoHotReloadFromIDE
if errorlevel 1 goto :failed
set "MODE="
if /i "%~1"=="-RivWayChaos" set "MODE=-RivWayChaos"
start "RivWay" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0RivWay.uproject" -game %MODE% -windowed -ResX=1280 -ResY=720 -NoSplash
popd
exit /b 0
:failed
popd
pause
exit /b 1
