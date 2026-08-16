@echo off
setlocal
title AI Plant Doctor - Qwen Gateway
cd /d "%~dp0"
"C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0start_qwen_gateway.ps1"
set "GATEWAY_EXIT=%ERRORLEVEL%"
echo.
if not "%GATEWAY_EXIT%"=="0" echo Gateway exited with error code %GATEWAY_EXIT%.
echo Press any key to close this window.
pause >nul
exit /b %GATEWAY_EXIT%
