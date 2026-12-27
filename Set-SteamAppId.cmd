@echo off
setlocal
python -I "%~dp0Tools\steam_config.py" %*
exit /b %ERRORLEVEL%
