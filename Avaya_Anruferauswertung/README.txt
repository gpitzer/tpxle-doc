AVAYA / IP OFFICE – ANRUFAUSWERTUNG

Start:
1. Ordner auf den Auswerte-PC kopieren.
2. Start.bat doppelklicken.
3. SQL-Kennwort für AVAYA_SERVICE eingeben.
4. Die Auswertung wird geladen.

Ansichten (Auswahlfeld "Ansicht"):
- Einzelanrufe (Zeit, Richtung, Anrufer, angerufene Nummer, Dauer, Call-ID)
- Je Anrufer (Anzahl, heute, Gesamtdauer, Ø Dauer, erster/letzter Anruf)
- Je angerufene Nummer
- Je Tag
- Je Stunde (Auslastung nach Uhrzeit)
Doppelklick auf eine Zeile in "Je Anrufer", "Je angerufene Nummer" oder "Je Tag"
zeigt die zugehörigen Einzelanrufe.

Filter:
- Zeitraum von/bis (mit Uhrzeit) + Schnellauswahl Heute, Gestern, 7 Tage, 30 Tage,
  Dieser Monat, Dieses Jahr
- Richtung (Werte werden aus der Datenbank gelesen, z. B. I = eingehend)
- Anrufer-Nummer (Teilsuche) und angerufene Nummer (Teilsuche)
- Gesprächsdauer von/bis in Sekunden (z. B. ab 1 s = nur angenommene Gespräche)
- Maximale Zeilenzahl

Weitere Funktionen:
- Spaltenköpfe anklicken = sortieren
- Export als CSV (Excel-tauglich, Semikolon, UTF-8)
- Kopieren in die Zwischenablage (direkt in Excel einfügbar)
- Auto-Aktualisierung alle 30 Sekunden
- Zurücksetzen der Filter

Verbindung:
SQL Server: 192.168.11.16,1433 (Instanz JTLWAWI, fester TCP-Port 1433)
Datenbank: Hotline
Tabelle: dbo.AvayaCalls
SQL-Benutzer: AVAYA_SERVICE (benötigt nur SELECT-Recht auf dbo.AvayaCalls)

Voraussetzungen:
- Windows mit Windows PowerShell 4.0 oder neuer
- Netzwerkzugriff auf den SQL Server (TCP 1433 in der Windows-Firewall freigeben)

Sicherheit:
Das Kennwort wird bei jedem Start abgefragt und nicht gespeichert.
Das Tool führt nur lesende Abfragen aus. Alle Filterwerte werden als SQL-Parameter übergeben.

Hinweis:
Rufnummern werden so angezeigt, wie sie in CLI / CalledNumber gespeichert wurden.
