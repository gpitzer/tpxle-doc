# Legt eine Desktop-Verknuepfung "Avaya Anrufauswertung" mit Telefonhoerer-Icon an.
$dir = $PSScriptRoot
$desktop = [Environment]::GetFolderPath('Desktop')
$ws = New-Object -ComObject WScript.Shell
$lnk = $ws.CreateShortcut((Join-Path $desktop 'Avaya Anrufauswertung.lnk'))
$lnk.TargetPath = Join-Path $env:WINDIR 'System32\wscript.exe'
$lnk.Arguments = '"' + (Join-Path $dir 'Start.vbs') + '"'
$lnk.WorkingDirectory = $dir
$lnk.IconLocation = (Join-Path $dir 'Telefon.ico') + ',0'
$lnk.Description = 'Avaya / IP Office Anrufauswertung'
$lnk.Save()
Add-Type -AssemblyName System.Windows.Forms
[void][System.Windows.Forms.MessageBox]::Show('Verknüpfung wurde auf dem Desktop angelegt. Den Programmordner bitte nicht verschieben oder löschen.', 'Avaya Anrufauswertung')
