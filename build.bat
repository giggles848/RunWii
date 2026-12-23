@echo off
rem Builds RunWii.dol with the devkitPro MSYS2 shell.
cd /d "%~dp0"
set CHERE_INVOKING=1
C:\devkitPro\msys2\usr\bin\bash.exe -lc "make 2>&1 | tee build.log"
pause
