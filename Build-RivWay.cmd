@echo off
setlocal
pushd "%~dp0"
set "UE=%USERPROFILE%\Epic Games\UE_5.9\Engine"
set "PROJECT=%CD%\RivWay.uproject"
set "OUT=%CD%\..\RivWay-Win64"
call "%UE%\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=%PROJECT%" -noP4 -platform=Win64 -clientconfig=Development -build -cook -map=/Game/Maps/TestPad -stage -pak -archive "-archivedirectory=%OUT%" -unattended -nodebuginfo -utf8output -NoCodeSign -NoXGE -UbtArgs="-MaxParallelActions=4"
if not errorlevel 1 python -I "%CD%\Tools\brand_launcher.py"
if not errorlevel 1 if /i "%~1"=="--zip" python -I "%CD%\Tools\archive_windows.py"
set "RESULT=%ERRORLEVEL%"
if "%RESULT%"=="0" echo Ready: "%OUT%\Windows\RivWay.exe"
popd
exit /b %RESULT%
