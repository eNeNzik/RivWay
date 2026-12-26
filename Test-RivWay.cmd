@echo off
setlocal
python "%~dp0Tools\run_bot.py"
exit /b %ERRORLEVEL%
