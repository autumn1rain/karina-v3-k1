@echo off
cd /d "%~dp0"
make -j2 ENABLE_HW_K1=1
pause
