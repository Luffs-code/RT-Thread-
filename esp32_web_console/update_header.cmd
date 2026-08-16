@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0generate_header.ps1" -OutputFile "%~dp0esp32_plant_doctor\esp32_page.h"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0generate_header.ps1" -OutputFile "%~dp0esp32_page.h"
if errorlevel 1 pause
