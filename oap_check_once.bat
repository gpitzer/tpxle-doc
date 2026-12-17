@echo off
setlocal EnableDelayedExpansion
rem ------------------------------------------------------------
rem  Einmalige Pruefung (Aufruf alle 5 Minuten z.B. per
rem  Windows-Aufgabenplaner). Enthaelt die Logdatei in den
rem  letzten 5 Minuten "OAP supervised client lost", erscheint
rem  ein Popup "OAP offline!!!".
rem
rem  Testmodus:  oap_check_once.bat test
rem  (ignoriert die Uhrzeit, sucht nur nach dem Text)
rem ------------------------------------------------------------

rem === Einstellungen ===========================================
set "LOGFILE=C:\logs\syslog.txt"
set "SEARCH=OAP supervised client lost"
set "WINDOW=5"
set "POPUPTEXT=OAP offline!!!"
rem =============================================================

if not exist "%LOGFILE%" (
    echo Logdatei nicht gefunden: %LOGFILE%
    exit /b 1
)

set "MATCH="

if /i "%~1"=="test" (
    findstr /C:"%SEARCH%" "%LOGFILE%" >nul && set "MATCH=1"
) else (
    rem Zeitstempel der letzten %WINDOW% Minuten im Log-Format "yyyy-MM-dd HH.mm"
    for /f "usebackq delims=" %%T in (`powershell -NoProfile -Command "0..(%WINDOW%-1) ^| ForEach-Object { (Get-Date).AddMinutes(-$_).ToString('yyyy-MM-dd HH.mm') }"`) do (
        findstr /C:"%SEARCH%" "%LOGFILE%" | findstr /C:"Time:%%T" >nul && set "MATCH=1"
    )
)

if defined MATCH (
    echo [%date% %time%] Treffer - zeige Popup
    powershell -NoProfile -Command "Add-Type -AssemblyName System.Windows.Forms; [System.Windows.Forms.MessageBox]::Show('%POPUPTEXT%','OAP Ueberwachung','OK','Warning') | Out-Null"
) else (
    echo [%date% %time%] Kein Treffer
)
exit /b 0
