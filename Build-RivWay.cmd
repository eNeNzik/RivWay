@echo off
setlocal
pushd "%~dp0"
set "UE=%USERPROFILE%\Epic Games\UE_5.9\Engine"
set "PROJECT=%CD%\RivWay.uproject"
set "OUT=%CD%\..\RivWay-Win64"
rem With a current RivWayEditor build, leave a running Live Coding session alone.
set "EDITOR_FLAG="
if /i "%~2"=="--reuse-editor" set "EDITOR_FLAG=-skipbuildeditor"
rem Concurrent checkouts share the engine's AutomationTool instance.
call "%UE%\Build\BatchFiles\RunUAT.bat" BuildCookRun -WaitForUATMutex "-project=%PROJECT%" -noP4 -platform=Win64 -clientconfig=Development -build %EDITOR_FLAG% -cook -map=/Game/Maps/TestPad -stage -pak -archive "-archivedirectory=%OUT%" -unattended -nodebuginfo -utf8output -NoCodeSign -NoXGE -UbtArgs="-MaxParallelActions=4"
if not errorlevel 1 python -I "%CD%\Tools\brand_launcher.py"
if not errorlevel 1 if /i "%~1"=="--zip" python -I "%CD%\Tools\archive_windows.py"
set "RESULT=%ERRORLEVEL%"
if "%RESULT%"=="0" echo Ready: "%OUT%\Windows\RivWay.exe"
popd
exit /b %RESULT%
