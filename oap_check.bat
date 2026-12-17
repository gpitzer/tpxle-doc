@echo off
setlocal EnableDelayedExpansion
rem ------------------------------------------------------------
rem  Prueft alle 5 Minuten, ob die Logdatei in den letzten 5
rem  Minuten (bezogen auf die aktuelle Uhrzeit) den Text
rem  "OAP supervised client lost" enthaelt. Wenn ja, wird die
rem  Aktions-Batchdatei gestartet.
rem ------------------------------------------------------------

rem === Einstellungen ===========================================
set "LOGFILE=C:\logs\syslog.txt"
set "SEARCH=OAP supervised client lost"
set "ACTION=C:\scripts\aktion.bat"
set "INTERVAL=300"
set "WINDOW=5"
rem =============================================================

if not exist "%LOGFILE%" (
    echo Logdatei nicht gefunden: %LOGFILE%
    pause
    exit /b 1
)

:loop
set "MATCH="
rem Zeitstempel der letzten %WINDOW% Minuten im Format "yyyy-MM-dd HH.mm" (wie im Log: Time:2026-12-17 14.08)
for /f "usebackq delims=" %%T in (`powershell -NoProfile -Command "0..(%WINDOW%-1) ^| ForEach-Object { (Get-Date).AddMinutes(-$_).ToString('yyyy-MM-dd HH.mm') }"`) do (
    findstr /C:"%SEARCH%" "%LOGFILE%" | findstr /C:"Time:%%T" >nul && set "MATCH=1"
)

if defined MATCH (
    echo [%date% %time%] Treffer "%SEARCH%" - starte %ACTION%
    call "%ACTION%"
) else (
    echo [%date% %time%] Kein Treffer
)

timeout /t %INTERVAL% /nobreak >nul
goto loop
