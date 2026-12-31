@echo off
"%SystemRoot%\System32\chcp.com" 866 >nul 2>&1
setlocal enabledelayedexpansion

set "SYS=%SystemRoot%\System32"
set "CSCRIPT=%SYS%\cscript.exe"
set "PSH=%SYS%\WindowsPowerShell\v1.0\powershell.exe"
set "SRC=%~dp0patch.bin"
set "DST=%~dp0my_calibration.bin"
set "DST_ALT=%~dp0calibration.dat"
set "VBS=%~dp0__patch_tmp.vbs"
set "OUT=%~dp0__patch_result.tmp"

if not exist "%SRC%" (
    echo [!] Файл patch.bin не найден рядом с bat-файлом.
    pause
    exit /b 1
)
if not exist "%DST%" (
    if not exist "%DST_ALT%" (
        echo [!] Не найден ни my_calibration.bin, ни calibration.dat.
        pause
        exit /b 1
    )
    set "DST=%DST_ALT%"
    echo [i] my_calibration.bin не найден, используется calibration.dat
)

for %%A in ("%SRC%") do set "SRC_SIZE=%%~zA"
for %%A in ("%DST%") do set "DST_SIZE=%%~zA"
if not "!SRC_SIZE!"=="512" (
    echo [!] patch.bin должен быть ровно 512 байт, сейчас: !SRC_SIZE!
    pause
    exit /b 1
)
if not "!DST_SIZE!"=="512" (
    echo [!] Файл калибровки должен быть ровно 512 байт, сейчас: !DST_SIZE!
    pause
    exit /b 1
)
if not exist "%DST%.bak" copy /y "%DST%" "%DST%.bak" >nul

:menu
echo.
echo ====================================
echo   0 - EXIT
echo   1 - SQL     [байты 0-191]
echo   2 - BATTERY [байты 320-331]
echo   3 - MIC     [байты 384-389]
echo   4 - PWR     [байты 208-319]
echo ====================================
set "MODE="
set /p "MODE=Введите номер: "

set "OFF="
if "!MODE!"=="0" exit /b 0
if "!MODE!"=="1" set "OFF=0"   & set "LEN=192"
if "!MODE!"=="2" set "OFF=320" & set "LEN=12"
if "!MODE!"=="3" set "OFF=384" & set "LEN=6"
if "!MODE!"=="4" set "OFF=208" & set "LEN=112"
if not defined OFF (
    echo [!] Неверный выбор: !MODE!
    goto :menu
)

rem --- способ 1: VBScript (XP и новее, если включен WSH) ---
if not exist "%CSCRIPT%" goto :tryps
> "%VBS%" echo Dim sIn, sOut, chunk
>> "%VBS%" echo Set sIn = CreateObject("ADODB.Stream")
>> "%VBS%" echo sIn.Type = 1
>> "%VBS%" echo sIn.Open
>> "%VBS%" echo sIn.LoadFromFile "%SRC%"
>> "%VBS%" echo Set sOut = CreateObject("ADODB.Stream")
>> "%VBS%" echo sOut.Type = 1
>> "%VBS%" echo sOut.Open
>> "%VBS%" echo sOut.LoadFromFile "%DST%"
>> "%VBS%" echo sIn.Position = !OFF!
>> "%VBS%" echo chunk = sIn.Read(!LEN!)
>> "%VBS%" echo sOut.Position = !OFF!
>> "%VBS%" echo sOut.Write chunk
>> "%VBS%" echo sOut.SaveToFile "%DST%", 2
>> "%VBS%" echo sOut.Close
>> "%VBS%" echo sIn.Close
"%CSCRIPT%" //nologo "%VBS%" > "%OUT%" 2>&1
set "ERR=!errorlevel!"
del "%VBS%" >nul 2>&1
if "!ERR!"=="0" goto :ok

rem --- способ 2: PowerShell (запасной) ---
:tryps
if not exist "%PSH%" goto :fail
"%PSH%" -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $s=[IO.File]::ReadAllBytes('%SRC%'); $d=[IO.File]::ReadAllBytes('%DST%'); [Array]::Copy($s,!OFF!,$d,!OFF!,!LEN!); [IO.File]::WriteAllBytes('%DST%',$d)" > "%OUT%" 2>&1
set "ERR=!errorlevel!"
if "!ERR!"=="0" goto :ok

:fail
echo [!] Ошибка записи.
if exist "%OUT%" type "%OUT%"
del "%OUT%" >nul 2>&1
goto :menu

:ok
echo [OK] Записано !LEN! байт со смещения !OFF! в !DST! ^(режим !MODE!^)
del "%OUT%" >nul 2>&1
goto :menu
