@echo off
setlocal
rem Double-click this file to rename the four Serial Hub COM ports.
rem It elevates PowerShell with UAC and runs rename_serial_hub_ports.ps1,
rem then restarts the devices so Device Manager refreshes immediately.
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "Start-Process -FilePath powershell.exe -Verb RunAs -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-NoExit','-File','%~dp0rename_serial_hub_ports.ps1','-Restart')"
