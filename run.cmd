@echo off
if not exist "%~dp0build\bin\joystick.exe" (
  echo Build first: powershell -File "%~dp0scripts\build.ps1"
  pause
  exit /b 1
)
start "" "%~dp0build\bin\joystick.exe"
