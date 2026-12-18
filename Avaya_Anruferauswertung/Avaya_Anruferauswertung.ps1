# Avaya / IP Office SMDR - Anrufauswertung (Windows GUI)
# Benoetigt Windows PowerShell 4.0+ und .NET Framework 4.x.
# SQL-Zugangsdaten werden bei Wunsch verschluesselt (Windows-DPAPI) im Benutzerprofil gespeichert.
# Es werden ausschliesslich SELECT-Abfragen auf dbo.AvayaCalls ausgefuehrt.

trap {
    try { Add-Type -AssemblyName System.Windows.Forms; [void][System.Windows.Forms.MessageBox]::Show(('FEHLER: ' + $_), 'Avaya Anrufauswertung', 'OK', 'Error') } catch { }
    break
}

# Eigene App-ID: Die Taskleiste zeigt dann das Fenster-Icon (Telefonhörer) statt des PowerShell-Symbols
try {
    Add-Type -Namespace Win32 -Name Shell -MemberDefinition '[DllImport("shell32.dll")] public static extern void SetCurrentProcessExplicitAppUserModelID([MarshalAs(UnmanagedType.LPWStr)] string AppID);'
    [Win32.Shell]::SetCurrentProcessExplicitAppUserModelID('Hotline.AvayaAnrufauswertung')
}
catch { }

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Data

[System.Windows.Forms.Application]::EnableVisualStyles()

$server   = '192.168.11.16,1433'
$database = 'Hotline'
$sqlUser  = 'AVAYA_SERVICE'

$iconPath = Join-Path $PSScriptRoot 'Telefon.ico'

function Show-Login([string]$user, [string]$info) {
    $f = New-Object System.Windows.Forms.Form
    $f.Text = 'SQL-Anmeldung'
    $f.Size = New-Object System.Drawing.Size(380, 250)
    $f.StartPosition = 'CenterScreen'
    $f.FormBorderStyle = 'FixedDialog'
    $f.MaximizeBox = $false; $f.MinimizeBox = $false
    $f.TopMost = $true
    if (Test-Path $iconPath) { $f.Icon = New-Object System.Drawing.Icon($iconPath) }
    $l0 = New-Object System.Windows.Forms.Label
    $l0.Text = $info; $l0.Location = New-Object System.Drawing.Point(15, 12); $l0.Size = New-Object System.Drawing.Size(340, 20)
    $l1 = New-Object System.Windows.Forms.Label
    $l1.Text = 'Benutzer:'; $l1.Location = New-Object System.Drawing.Point(15, 50); $l1.AutoSize = $true
    $tu = New-Object System.Windows.Forms.TextBox
    $tu.Text = $user; $tu.Location = New-Object System.Drawing.Point(100, 46); $tu.Width = 240
    $l2 = New-Object System.Windows.Forms.Label
    $l2.Text = 'Kennwort:'; $l2.Location = New-Object System.Drawing.Point(15, 85); $l2.AutoSize = $true
    $tp = New-Object System.Windows.Forms.TextBox
    $tp.UseSystemPasswordChar = $true; $tp.Location = New-Object System.Drawing.Point(100, 81); $tp.Width = 240
    $cb = New-Object System.Windows.Forms.CheckBox
    $cb.Text = 'Kennwort auf diesem PC speichern (verschlüsselt)'; $cb.Checked = $true
    $cb.Location = New-Object System.Drawing.Point(18, 112); $cb.Size = New-Object System.Drawing.Size(340, 22)
    $ok = New-Object System.Windows.Forms.Button
    $ok.Text = 'Anmelden'; $ok.Location = New-Object System.Drawing.Point(160, 160); $ok.Size = New-Object System.Drawing.Size(90, 28)
    $ok.DialogResult = 'OK'
    $ca = New-Object System.Windows.Forms.Button
    $ca.Text = 'Abbrechen'; $ca.Location = New-Object System.Drawing.Point(260, 160); $ca.Size = New-Object System.Drawing.Size(90, 28)
    $ca.DialogResult = 'Cancel'
    $f.AcceptButton = $ok; $f.CancelButton = $ca
    $f.Controls.AddRange(@($l0, $l1, $tu, $l2, $tp, $cb, $ok, $ca))
    $f.Add_Shown({ $f.Activate(); $tp.Focus() })
    if ($f.ShowDialog() -ne 'OK') { return $null }
    return @{ User = $tu.Text; Password = $tp.Text; Save = $cb.Checked }
}

# Gespeicherte Anmeldung: Windows-DPAPI (nur dieser Windows-Benutzer auf diesem PC kann sie entschlüsseln)
$loginFile = Join-Path $env:APPDATA 'AvayaAnruferauswertung\login.xml'

function Set-Login([string]$user, [string]$pw) {
    $script:connectionString = "Server=$server;Database=$database;User ID=$user;Password=$pw;Encrypt=False;TrustServerCertificate=True;Application Name=Avaya Anrufauswertung;"
}

function Get-SavedLogin {
    if (Test-Path $loginFile) {
        try {
            $c = Import-Clixml $loginFile
            return @{ User = $c.UserName; Password = $c.GetNetworkCredential().Password }
        }
        catch { }
    }
    return $null
}

function Request-Login {
    $saved = Get-SavedLogin
    $u = $sqlUser
    if ($saved) { $u = $saved.User }
    $l = Show-Login $u "SQL-Anmeldung für $server / $database"
    if ($null -eq $l) { return $false }
    Set-Login $l.User $l.Password
    if ($l.Save) {
        $dir = Split-Path $loginFile
        if (-not (Test-Path $dir)) { [void](New-Item -ItemType Directory -Path $dir) }
        $sec = ConvertTo-SecureString $l.Password -AsPlainText -Force
        (New-Object System.Management.Automation.PSCredential($l.User, $sec)) | Export-Clixml $loginFile
    }
    else {
        Remove-Item $loginFile -ErrorAction SilentlyContinue
    }
    return $true
}

$saved = Get-SavedLogin
if ($saved) { Set-Login $saved.User $saved.Password; $saved = $null }
elseif (-not (Request-Login)) { exit }

$script:table = $null

# ------------------------------------------------------------------ Hilfsfunktionen
function Add-Param($cmd, $name, $type, $value, $size = 0) {
    if ($size -gt 0) { $p = $cmd.Parameters.Add($name, $type, $size) }
    else             { $p = $cmd.Parameters.Add($name, $type) }
    $p.Value = $value
}

function Escape-Like([string]$s) {
    $s = $s.Replace('\', '\\').Replace('%', '\%').Replace('_', '\_').Replace('[', '\[')
    return $s
}

# Sekunden -> h:mm:ss (SQL-Ausdruck)
function Get-DurSql([string]$e) {
    return "CAST(($e)/3600 AS varchar(12)) + ':' + RIGHT('0' + CAST((($e)%3600)/60 AS varchar(2)),2) + ':' + RIGHT('0' + CAST(($e)%60 AS varchar(2)),2)"
}

function Format-Dur([long]$sec) {
    $h = [math]::Floor($sec / 3600)
    $m = [math]::Floor(($sec % 3600) / 60)
    $s = $sec % 60
    return ('{0}:{1:00}:{2:00}' -f $h, $m, $s)
}

function Get-Trunc([datetime]$v) {
    return (New-Object DateTime $v.Year, $v.Month, $v.Day, $v.Hour, $v.Minute, 0)
}

function New-Lbl($text, $x, $y) {
    $l = New-Object System.Windows.Forms.Label
    $l.Text = $text
    $l.Location = New-Object System.Drawing.Point($x, $y)
    $l.AutoSize = $true
    $form.Controls.Add($l)
    return $l
}

# ------------------------------------------------------------------ Formular
$form = New-Object System.Windows.Forms.Form
$form.Text = 'Avaya / IP Office – Anrufauswertung'
$form.Size = New-Object System.Drawing.Size(1200, 760)
$form.MinimumSize = New-Object System.Drawing.Size(1000, 560)
$form.StartPosition = 'CenterScreen'
if (Test-Path $iconPath) { $form.Icon = New-Object System.Drawing.Icon($iconPath) }

# --- Zeile 1: Zeitraum, Richtung, Dauer
[void](New-Lbl 'Von:' 15 18)
$dtFrom = New-Object System.Windows.Forms.DateTimePicker
$dtFrom.Format = 'Custom'
$dtFrom.CustomFormat = 'dd.MM.yyyy HH:mm'
$dtFrom.Value = (Get-Date).Date.AddDays(-30)
$dtFrom.Location = New-Object System.Drawing.Point(50, 14)
$dtFrom.Width = 135
$form.Controls.Add($dtFrom)

[void](New-Lbl 'Bis:' 200 18)
$dtTo = New-Object System.Windows.Forms.DateTimePicker
$dtTo.Format = 'Custom'
$dtTo.CustomFormat = 'dd.MM.yyyy HH:mm'
$dtTo.Value = (Get-Date).Date.AddDays(1).AddMinutes(-1)
$dtTo.Location = New-Object System.Drawing.Point(235, 14)
$dtTo.Width = 135
$form.Controls.Add($dtTo)

[void](New-Lbl 'Richtung:' 390 18)
$cmbDir = New-Object System.Windows.Forms.ComboBox
$cmbDir.DropDownStyle = 'DropDownList'
$cmbDir.Location = New-Object System.Drawing.Point(450, 14)
$cmbDir.Width = 80
[void]$cmbDir.Items.Add('Alle')
$cmbDir.SelectedIndex = 0
$form.Controls.Add($cmbDir)

[void](New-Lbl 'Dauer ab (s):' 550 18)
$numMin = New-Object System.Windows.Forms.NumericUpDown
$numMin.Minimum = 0; $numMin.Maximum = 999999; $numMin.Value = 0
$numMin.Location = New-Object System.Drawing.Point(625, 14)
$numMin.Width = 70
$form.Controls.Add($numMin)

[void](New-Lbl 'bis (s, 0 = unbegrenzt):' 710 18)
$numMax = New-Object System.Windows.Forms.NumericUpDown
$numMax.Minimum = 0; $numMax.Maximum = 999999; $numMax.Value = 0
$numMax.Location = New-Object System.Drawing.Point(850, 14)
$numMax.Width = 70
$form.Controls.Add($numMax)

# --- Zeile 2: Suche, Ansicht, Limit, Buttons
[void](New-Lbl 'Anrufer (CLI):' 15 53)
$txtCli = New-Object System.Windows.Forms.TextBox
$txtCli.Location = New-Object System.Drawing.Point(100, 49)
$txtCli.Width = 140
$form.Controls.Add($txtCli)

[void](New-Lbl 'Angerufene Nr.:' 255 53)
$txtCalled = New-Object System.Windows.Forms.TextBox
$txtCalled.Location = New-Object System.Drawing.Point(350, 49)
$txtCalled.Width = 140
$form.Controls.Add($txtCalled)

[void](New-Lbl 'Ansicht:' 505 53)
$cmbView = New-Object System.Windows.Forms.ComboBox
$cmbView.DropDownStyle = 'DropDownList'
$cmbView.Location = New-Object System.Drawing.Point(555, 49)
$cmbView.Width = 170
[void]$cmbView.Items.AddRange(@('Einzelanrufe (Detail)', 'Je Anrufer', 'Je angerufene Nummer', 'Je Tag', 'Je Stunde'))
$cmbView.SelectedIndex = 1
$form.Controls.Add($cmbView)

[void](New-Lbl 'Max. Zeilen:' 740 53)
$cmbLimit = New-Object System.Windows.Forms.ComboBox
$cmbLimit.DropDownStyle = 'DropDownList'
$cmbLimit.Location = New-Object System.Drawing.Point(815, 49)
$cmbLimit.Width = 75
[void]$cmbLimit.Items.AddRange(@('1000', '5000', '20000', '100000'))
$cmbLimit.SelectedIndex = 1
$form.Controls.Add($cmbLimit)

$btnRefresh = New-Object System.Windows.Forms.Button
$btnRefresh.Text = 'Aktualisieren'
$btnRefresh.Location = New-Object System.Drawing.Point(910, 45)
$btnRefresh.Size = New-Object System.Drawing.Size(110, 28)
$form.Controls.Add($btnRefresh)
$form.AcceptButton = $btnRefresh

$btnReset = New-Object System.Windows.Forms.Button
$btnReset.Text = 'Zurücksetzen'
$btnReset.Location = New-Object System.Drawing.Point(1030, 45)
$btnReset.Size = New-Object System.Drawing.Size(100, 28)
$form.Controls.Add($btnReset)

# --- Zeile 3: Schnellauswahl, Export, Auto-Refresh
[void](New-Lbl 'Zeitraum:' 15 88)
$presets = [ordered]@{ 'Heute' = 'today'; 'Gestern' = 'yesterday'; '7 Tage' = 'w'; '30 Tage' = 'm'; 'Dieser Monat' = 'month'; 'Dieses Jahr' = 'year' }
$px = 75
$btnPreset = @{}
foreach ($k in $presets.Keys) {
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $k
    $b.Tag = $presets[$k]
    $b.Location = New-Object System.Drawing.Point($px, 83)
    $b.Size = New-Object System.Drawing.Size(85, 26)
    $form.Controls.Add($b)
    $btnPreset[$k] = $b
    $px += 90
}

$btnExport = New-Object System.Windows.Forms.Button
$btnExport.Text = 'Export CSV …'
$btnExport.Location = New-Object System.Drawing.Point(640, 83)
$btnExport.Size = New-Object System.Drawing.Size(100, 26)
$form.Controls.Add($btnExport)

$btnCopy = New-Object System.Windows.Forms.Button
$btnCopy.Text = 'Kopieren'
$btnCopy.Location = New-Object System.Drawing.Point(750, 83)
$btnCopy.Size = New-Object System.Drawing.Size(80, 26)
$form.Controls.Add($btnCopy)

$chkAuto = New-Object System.Windows.Forms.CheckBox
$chkAuto.Text = 'Auto-Aktualisierung (30 s)'
$chkAuto.Location = New-Object System.Drawing.Point(850, 85)
$chkAuto.AutoSize = $true
$form.Controls.Add($chkAuto)

$btnLogin = New-Object System.Windows.Forms.Button
$btnLogin.Text = 'Anmeldung …'
$btnLogin.Location = New-Object System.Drawing.Point(1030, 83)
$btnLogin.Size = New-Object System.Drawing.Size(100, 26)
$form.Controls.Add($btnLogin)

# --- Tabelle
$grid = New-Object System.Windows.Forms.DataGridView
$grid.Location = New-Object System.Drawing.Point(15, 120)
$grid.Size = New-Object System.Drawing.Size(1150, 555)
$grid.Anchor = 'Top,Bottom,Left,Right'
$grid.ReadOnly = $true
$grid.AllowUserToAddRows = $false
$grid.AllowUserToDeleteRows = $false
$grid.AutoSizeColumnsMode = 'Fill'
$grid.SelectionMode = 'FullRowSelect'
$grid.MultiSelect = $true
$grid.RowHeadersVisible = $false
$grid.BackgroundColor = [System.Drawing.Color]::White
$grid.AlternatingRowsDefaultCellStyle.BackColor = [System.Drawing.Color]::FromArgb(240, 245, 250)
$form.Controls.Add($grid)

$status = New-Object System.Windows.Forms.Label
$status.Location = New-Object System.Drawing.Point(15, 685)
$status.Size = New-Object System.Drawing.Size(1150, 25)
$status.Anchor = 'Bottom,Left,Right'
$status.Text = 'Bereit.  Tipp: Doppelklick auf eine Gruppenzeile zeigt die zugehörigen Einzelanrufe.'
$form.Controls.Add($status)

$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 30000

# ------------------------------------------------------------------ Datenbank
function Load-Directions {
    $connection = New-Object System.Data.SqlClient.SqlConnection($connectionString)
    try {
        $cmd = $connection.CreateCommand()
        $cmd.CommandTimeout = 15
        $cmd.CommandText = 'SELECT DISTINCT Direction FROM dbo.AvayaCalls WHERE Direction IS NOT NULL ORDER BY Direction;'
        $connection.Open()
        $r = $cmd.ExecuteReader()
        while ($r.Read()) { [void]$cmbDir.Items.Add([string]$r[0]) }
        $r.Close()
    }
    catch { }   # Richtungsliste ist optional
    finally {
        if ($connection.State -ne 'Closed') { $connection.Close() }
        $connection.Dispose()
    }
}

function Load-Calls {
    $from = Get-Trunc $dtFrom.Value
    $toEx = (Get-Trunc $dtTo.Value).AddMinutes(1)
    if ($toEx -le $from) {
        [System.Windows.Forms.MessageBox]::Show('Das Bis-Datum muss nach dem Von-Datum liegen.', 'Zeitraum', 'OK', 'Warning') | Out-Null
        return
    }
    $max = [int]$cmbLimit.SelectedItem
    $view = $cmbView.SelectedIndex

    $status.Text = 'Daten werden geladen ...'
    $form.Refresh()

    $connection = New-Object System.Data.SqlClient.SqlConnection($connectionString)
    try {
        $command = $connection.CreateCommand()
        $command.CommandTimeout = 60

        # --- WHERE zusammenbauen (nur Parameter, keine Benutzereingaben im SQL-Text)
        $conds = New-Object System.Collections.ArrayList
        [void]$conds.Add('CallDate >= @From')
        [void]$conds.Add('CallDate < @ToEx')
        Add-Param $command '@From' ([System.Data.SqlDbType]::DateTime) $from
        Add-Param $command '@ToEx' ([System.Data.SqlDbType]::DateTime) $toEx

        if ($cmbDir.SelectedIndex -gt 0) {
            [void]$conds.Add('Direction = @Dir')
            Add-Param $command '@Dir' ([System.Data.SqlDbType]::NVarChar) ([string]$cmbDir.SelectedItem) 20
        }
        $s = $txtCli.Text.Trim()
        if ($s -ne '') {
            [void]$conds.Add("CLI LIKE @Cli ESCAPE '\'")
            Add-Param $command '@Cli' ([System.Data.SqlDbType]::NVarChar) ('%' + (Escape-Like $s) + '%') 120
        }
        $s = $txtCalled.Text.Trim()
        if ($s -ne '') {
            [void]$conds.Add("CalledNumber LIKE @Called ESCAPE '\'")
            Add-Param $command '@Called' ([System.Data.SqlDbType]::NVarChar) ('%' + (Escape-Like $s) + '%') 120
        }
        if ([int]$numMin.Value -gt 0) {
            [void]$conds.Add('ISNULL(DurationSeconds,0) >= @DurMin')
            Add-Param $command '@DurMin' ([System.Data.SqlDbType]::Int) ([int]$numMin.Value)
        }
        if ([int]$numMax.Value -gt 0) {
            [void]$conds.Add('ISNULL(DurationSeconds,0) <= @DurMax')
            Add-Param $command '@DurMax' ([System.Data.SqlDbType]::Int) ([int]$numMax.Value)
        }
        $where = 'WHERE ' + ($conds -join ' AND ')

        $durRow = Get-DurSql 'ISNULL(DurationSeconds,0)'
        $durSum = Get-DurSql 'SUM(CAST(ISNULL(DurationSeconds,0) AS bigint))'

        switch ($view) {
            0 {
                Add-Param $command '@Max' ([System.Data.SqlDbType]::Int) $max
                $sql = @'
SELECT TOP (@Max)
    CallDate AS [Zeit],
    Direction AS [Richtung],
    ISNULL(CLI, N'') AS [Anrufer],
    ISNULL(CalledNumber, N'') AS [Angerufene Nummer],
    {DURROW} AS [Dauer],
    ISNULL(DurationSeconds, 0) AS [Sek.],
    CallID AS [Call-ID]
FROM dbo.AvayaCalls
{WHERE}
ORDER BY CallDate DESC;
'@
            }
            1 {
                $sql = @'
SELECT TOP (@Max)
    ISNULL(CLI, N'(unbekannt)') AS [Anrufer],
    COUNT(*) AS [Anrufe],
    SUM(CASE WHEN CallDate >= CONVERT(date, GETDATE())
             AND CallDate < DATEADD(day, 1, CONVERT(date, GETDATE()))
             THEN 1 ELSE 0 END) AS [Heute],
    {DURSUM} AS [Gesamtdauer],
    AVG(ISNULL(DurationSeconds, 0)) AS [Ø Sek.],
    MIN(CallDate) AS [Erster Anruf],
    MAX(CallDate) AS [Letzter Anruf]
FROM dbo.AvayaCalls
{WHERE}
GROUP BY CLI
ORDER BY MAX(CallDate) DESC;
'@
                Add-Param $command '@Max' ([System.Data.SqlDbType]::Int) $max
            }
            2 {
                $sql = @'
SELECT TOP (@Max)
    ISNULL(CalledNumber, N'(unbekannt)') AS [Angerufene Nummer],
    COUNT(*) AS [Anrufe],
    SUM(CASE WHEN CallDate >= CONVERT(date, GETDATE())
             AND CallDate < DATEADD(day, 1, CONVERT(date, GETDATE()))
             THEN 1 ELSE 0 END) AS [Heute],
    {DURSUM} AS [Gesamtdauer],
    AVG(ISNULL(DurationSeconds, 0)) AS [Ø Sek.],
    MIN(CallDate) AS [Erster Anruf],
    MAX(CallDate) AS [Letzter Anruf]
FROM dbo.AvayaCalls
{WHERE}
GROUP BY CalledNumber
ORDER BY MAX(CallDate) DESC;
'@
                Add-Param $command '@Max' ([System.Data.SqlDbType]::Int) $max
            }
            3 {
                $sql = @'
SELECT TOP (@Max)
    CONVERT(date, CallDate) AS [Datum],
    COUNT(*) AS [Anrufe],
    COUNT(DISTINCT CLI) AS [Verschiedene Anrufer],
    {DURSUM} AS [Gesamtdauer],
    AVG(ISNULL(DurationSeconds, 0)) AS [Ø Sek.]
FROM dbo.AvayaCalls
{WHERE}
GROUP BY CONVERT(date, CallDate)
ORDER BY CONVERT(date, CallDate) DESC;
'@
                Add-Param $command '@Max' ([System.Data.SqlDbType]::Int) $max
            }
            4 {
                $sql = @'
SELECT
    RIGHT('0' + CAST(DATEPART(hour, CallDate) AS varchar(2)), 2) + N':00' AS [Uhrzeit],
    COUNT(*) AS [Anrufe],
    COUNT(DISTINCT CLI) AS [Verschiedene Anrufer],
    {DURSUM} AS [Gesamtdauer],
    AVG(ISNULL(DurationSeconds, 0)) AS [Ø Sek.]
FROM dbo.AvayaCalls
{WHERE}
GROUP BY DATEPART(hour, CallDate)
ORDER BY DATEPART(hour, CallDate);
'@
            }
        }
        $command.CommandText = $sql.Replace('{WHERE}', $where).Replace('{DURROW}', $durRow).Replace('{DURSUM}', $durSum)

        $adapter = New-Object System.Data.SqlClient.SqlDataAdapter($command)
        $dt = New-Object System.Data.DataTable
        $connection.Open()
        [void]$adapter.Fill($dt)

        $script:table = $dt
        $grid.DataSource = $dt

        foreach ($col in $grid.Columns) {
            $t = $dt.Columns[$col.Name].DataType
            if ($t -eq [datetime]) {
                if ($col.Name -eq 'Datum') { $col.DefaultCellStyle.Format = 'dd.MM.yyyy' }
                elseif ($col.Name -eq 'Zeit') { $col.DefaultCellStyle.Format = 'dd.MM.yyyy HH:mm:ss' }
                else { $col.DefaultCellStyle.Format = 'dd.MM.yyyy HH:mm' }
            }
            elseif ($t -eq [int] -or $t -eq [long] -or $t -eq [decimal]) {
                $col.DefaultCellStyle.Alignment = 'MiddleRight'
            }
        }

        # --- Statusleiste
        $rows = $dt.Rows.Count
        $sec = [long]0
        $calls = [long]0
        foreach ($r in $dt.Rows) {
            if ($view -eq 0) { $calls++; $sec += [long]$r['Sek.'] }
            else { $calls += [long]$r['Anrufe'] }
        }
        $period = "$($from.ToString('dd.MM.yyyy HH:mm')) – $($toEx.AddMinutes(-1).ToString('dd.MM.yyyy HH:mm'))"
        $txt = "$rows Zeilen, $calls Anrufe. Zeitraum: $period."
        if ($view -eq 0) { $txt += " Gesamtdauer: $(Format-Dur $sec)." }
        if ($view -le 3 -and $rows -ge $max) { $txt += " ACHTUNG: Zeilenlimit ($max) erreicht – Ergebnis evtl. unvollständig." }
        $txt += "  (Stand $((Get-Date).ToString('HH:mm:ss')))"
        $status.Text = $txt
    }
    catch {
        $status.Text = 'Fehler beim Laden.'
        $msg = $_.Exception.Message
        if ($msg -match 'Anmeldung fehlgeschlagen|Login failed') { $msg += "`n`nTipp: Über die Schaltfläche 'Anmeldung …' Benutzer/Kennwort neu eingeben." }
        [System.Windows.Forms.MessageBox]::Show($msg, 'SQL-Fehler', 'OK', 'Error') | Out-Null
    }
    finally {
        if ($connection.State -ne 'Closed') { $connection.Close() }
        $connection.Dispose()
    }
}

# ------------------------------------------------------------------ Export / Kopieren
function Get-GridText([string]$sep, [bool]$quote) {
    if ($null -eq $script:table) { return $null }
    $sb = New-Object System.Text.StringBuilder
    $names = @()
    foreach ($c in $script:table.Columns) { $names += $c.ColumnName }
    [void]$sb.AppendLine(($names -join $sep))
    foreach ($rv in $script:table.DefaultView) {   # beruecksichtigt die Sortierung im Grid
        $vals = @()
        foreach ($c in $script:table.Columns) {
            $v = $rv[$c.ColumnName]
            if ($v -is [datetime]) { $v = $v.ToString('yyyy-MM-dd HH:mm:ss') }
            $v = [string]$v
            if ($quote) { $v = '"' + $v.Replace('"', '""') + '"' }
            else        { $v = $v.Replace("`t", ' ').Replace("`r", ' ').Replace("`n", ' ') }
            $vals += $v
        }
        [void]$sb.AppendLine(($vals -join $sep))
    }
    return $sb.ToString()
}

$btnExport.Add_Click({
    if ($null -eq $script:table -or $script:table.Rows.Count -eq 0) {
        [System.Windows.Forms.MessageBox]::Show('Keine Daten zum Exportieren.', 'Export', 'OK', 'Information') | Out-Null
        return
    }
    $dlg = New-Object System.Windows.Forms.SaveFileDialog
    $dlg.Filter = 'CSV-Datei (*.csv)|*.csv'
    $dlg.FileName = 'Anrufe_' + (Get-Date).ToString('yyyyMMdd_HHmm') + '.csv'
    if ($dlg.ShowDialog() -eq 'OK') {
        try {
            $text = Get-GridText ';' $true
            [System.IO.File]::WriteAllText($dlg.FileName, $text, (New-Object System.Text.UTF8Encoding($true)))
            $status.Text = "Export gespeichert: $($dlg.FileName)"
        }
        catch { [System.Windows.Forms.MessageBox]::Show($_.Exception.Message, 'Exportfehler', 'OK', 'Error') | Out-Null }
    }
})

$btnCopy.Add_Click({
    $text = Get-GridText "`t" $false
    if ($text) {
        [System.Windows.Forms.Clipboard]::SetText($text)
        $status.Text = 'Tabelle in die Zwischenablage kopiert (einfügbar in Excel).'
    }
})

# ------------------------------------------------------------------ Ereignisse
$btnRefresh.Add_Click({ Load-Calls })
$btnLogin.Add_Click({ if (Request-Login) { Load-Calls } })

$btnReset.Add_Click({
    $dtFrom.Value = (Get-Date).Date.AddDays(-30)
    $dtTo.Value = (Get-Date).Date.AddDays(1).AddMinutes(-1)
    $cmbDir.SelectedIndex = 0
    $txtCli.Text = ''
    $txtCalled.Text = ''
    $numMin.Value = 0
    $numMax.Value = 0
    $cmbView.SelectedIndex = 1
    Load-Calls
})

foreach ($b in $btnPreset.Values) {
    $b.Add_Click({
        param($sender, $e)
        $today = (Get-Date).Date
        switch ($sender.Tag) {
            'today'     { $f = $today;                              $t = $today }
            'yesterday' { $f = $today.AddDays(-1);                  $t = $today.AddDays(-1) }
            'w'         { $f = $today.AddDays(-6);                  $t = $today }
            'm'         { $f = $today.AddDays(-29);                 $t = $today }
            'month'     { $f = New-Object DateTime $today.Year, $today.Month, 1; $t = $today }
            'year'      { $f = New-Object DateTime $today.Year, 1, 1;            $t = $today }
        }
        $dtFrom.Value = $f
        $dtTo.Value = $t.AddDays(1).AddMinutes(-1)
        Load-Calls
    })
}

$cmbView.Add_SelectedIndexChanged({ if ($form.Visible) { Load-Calls } })

# Doppelklick auf Gruppenzeile -> Einzelanrufe dazu anzeigen
$grid.Add_CellDoubleClick({
    param($sender, $e)
    if ($e.RowIndex -lt 0) { return }
    $row = $grid.Rows[$e.RowIndex]
    switch ($cmbView.SelectedIndex) {
        1 {
            $v = [string]$row.Cells['Anrufer'].Value
            if ($v -ne '(unbekannt)') { $txtCli.Text = $v }
        }
        2 {
            $v = [string]$row.Cells['Angerufene Nummer'].Value
            if ($v -ne '(unbekannt)') { $txtCalled.Text = $v }
        }
        3 {
            $d = [datetime]$row.Cells['Datum'].Value
            $dtFrom.Value = $d.Date
            $dtTo.Value = $d.Date.AddDays(1).AddMinutes(-1)
        }
        default { return }
    }
    $cmbView.SelectedIndex = 0   # loest Load-Calls aus
})

$chkAuto.Add_CheckedChanged({ $timer.Enabled = $chkAuto.Checked })
$timer.Add_Tick({ Load-Calls })

$form.Add_Shown({
    Load-Directions
    Load-Calls
})

[void]$form.ShowDialog()
$timer.Dispose()
