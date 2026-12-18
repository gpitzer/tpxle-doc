AVAYA / IP OFFICE – ANRUFAUSWERTUNG

Start:
1. ZIP entpacken (vorher ggf. Rechtsklick > Eigenschaften > "Zulassen") und den Ordner dauerhaft ablegen.
2. Verknuepfung_erstellen.bat doppelklicken: legt auf dem Desktop die Verknüpfung
   "Avaya Anrufauswertung" mit Telefonhörer-Icon an.
3. Verknüpfung (oder Start.bat) doppelklicken. Es bleibt kein Konsolenfenster offen.
4. Beim ersten Start Benutzer/Kennwort eingeben; "Kennwort speichern" ist vorausgewählt.
   Mit der Schaltfläche "Anmeldung …" lassen sich die Zugangsdaten jederzeit ändern.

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

Einstellungen:
In Einstellungen.ini (Textdatei neben dem Skript) lassen sich Server, Datenbank, Benutzer,
Standard-Zeitraum, Standard-Ansicht, maximale Zeilenzahl und das Intervall der
Auto-Aktualisierung ändern. Änderungen wirken beim nächsten Start. Fehlt die Datei,
wird sie mit den Standardwerten neu angelegt.

Drucken / PDF:
- "Drucken …" öffnet die Druckvorschau der aktuellen Ansicht (Querformat, Kopfzeile auf
  jeder Seite, Seitenzahl) und druckt von dort auf den gewählten Drucker.
- "PDF …" speichert die aktuelle Ansicht direkt als PDF-Datei (benötigt den in Windows 10/11
  enthaltenen Drucker "Microsoft Print to PDF"). Gedruckt wird in der aktuellen Sortierung.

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
Das Kennwort wird auf Wunsch verschlüsselt (Windows-DPAPI) unter
%APPDATA%\AvayaAnruferauswertung\login.xml gespeichert. Nur derselbe Windows-Benutzer
auf demselben PC kann die Datei entschlüsseln. Zum Löschen die Datei entfernen oder
unter "Anmeldung …" das Häkchen entfernen und neu anmelden.
Das Tool führt nur lesende Abfragen aus. Alle Filterwerte werden als SQL-Parameter übergeben.

Hinweis:
Rufnummern werden so angezeigt, wie sie in CLI / CalledNumber gespeichert wurden.
