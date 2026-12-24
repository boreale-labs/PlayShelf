<!-- translated from docs/troubleshooting.md, sha256 0d5cc33f65d4 -->
# Fehlerbehebung

Was zu tun ist, wenn ein Katalog nicht gelesen werden kann, ein Server nicht gefunden wird, ein Download fehlschlägt oder ein installiertes Spiel nicht startet, und wie Sie einen Bericht senden.

## Der Katalog kann nicht gelesen werden

*Der Katalog konnte nicht gelesen werden*, mit dem Grund:

- **der Server antwortet nicht**: Prüfen Sie, ob er eingeschaltet ist und ob diese Konsole mit dem Netzwerk verbunden ist.
- **Nicht angemeldet**: Melden Sie sich an, über die Frage, die Pulka stellt, oder das Profil des Servers. Siehe [Kopplung](servers.md#kopplung).
- **Ihre Sitzung wurde geschlossen**: Der Server nimmt diese Konsole nicht mehr an, weil sie dort entfernt wurde oder ihr Zugang abgelaufen ist. Melden Sie sich erneut an, wenn Pulka es anbietet.
- **abgelehnt (der Schlüssel des Servers ist nicht der gepinnte)**: Der Server wurde neu installiert oder hat ein anderes Zertifikat bekommen. Wählen Sie *Diese Konsole › Abmelden* im Profil des Servers und melden Sie sich erneut an, nachdem Sie den neuen Schlüssel verglichen haben. Siehe [Zertifikate](servers.md#zertifikate).
- **ein anderer Server als der gekoppelte**: Die Adresse antwortet jetzt mit einem anderen Server; prüfen Sie sie oder koppeln Sie neu.
- **der Server spricht kein Lantern**: Die Adresse gehört nicht zu einem Lantern-Server. Ein Server anderer Art braucht eine [Bridge](https://github.com/boreale-labs/lantern-bridge).

**Neu lesen** unter dem Katalog liest ihn noch einmal vom Server.

## Kein Server im Netzwerk gefunden

*In diesem Netzwerk suchen* listet die Server auf, die auf eine Discovery-Anfrage an UDP-Port 47115 antworten (Lantern-Server tun das). Nichts gefunden:

- der Server ist aus oder in einem anderen Netzwerk als die Konsole (ein Gast-WLAN, ein anderes Subnetz);
- eine Firewall auf dem Computer des Servers blockiert UDP-Port 47115;
- der Server antwortet nicht auf Discovery: Fügen Sie ihn von Hand mit *Server hinzufügen* und seiner `https://`-Adresse hinzu.

## Ein Download schlägt fehl

Das Paket sagt, warum, und was zu tun ist: siehe [Wenn ein Download stoppt](downloads.md#wenn-ein-download-stoppt).

## Ein installiertes Spiel startet nicht

- sys-patch oder Sigpatches fehlen oder sind älter als die Firmware der Konsole: Aktualisieren Sie sie.
- Ein Update oder ein Zusatzinhalt braucht eine neuere Firmware als die der Konsole.
- Das Basisspiel fehlt: Ein Update oder ein Zusatzinhalt allein startet nicht. Die Seite des Spiels installiert, was fehlt.

## Namen oder Symbole fehlen

Ein Spiel, das nur durch seinen Dateinamen bekannt ist, bekommt seinen Namen und sein Symbol aus der Titeldatenbank: *Verbindungen › Spielinformationen › Namen und Symbole › Herunterladen*, dann ab und zu **Jetzt aktualisieren**. Eine Quelle, die fehlschlägt, sagt das unter *Quellen*, mit dem Grund. Ein Symbol, das noch fehlt, kommt von der Nlib API, wenn die Konsole online ist und *Symbole und Spielseiten von Nlib API* an ist; ein Spiel, das sie nicht kennt, wird erst nach einem Neustart von Pulka erneut angefragt. Eine Quelle, deren Version ein mehr als 45 Tage altes Datum ist, zeigt in ihrer Zeile *nicht aktualisiert seit N Tagen*: Sie veröffentlicht nichts mehr, daher fehlen ihr die Namen der seitdem erschienenen Spiele (Aktualisieren hilft nicht; die Nlib API oder die Namen des Servers springen ein).

## Einen Bericht senden

*Hilfe und Info › Hilfe & Diagnose*:

- **Diagnosebericht exportieren** speichert einen auf der SD-Karte, zum Anhängen an einen Fehlerbericht. Er enthält nie die Seriennummer der Konsole. Auch nicht die Adressen der Server: Für jede steht eine Marke (`<server-1>`, `<server-2>`…), auch im geteilten Protokoll.
- **Bericht senden…** legt ihn in einem geheimen Gist Ihres GitHub-Kontos ab und zeigt seinen Link mit einem QR-Code.
- Ganz ohne Netzwerk oder Konto kann der Bericht die Konsole als Fotos verlassen: Im Entwicklermodus zeigt *Diagnosebericht anzeigen*, dann **R**, ihn als QR-Codes (vier pro Seite, der Anfang des Logs wird weggelassen, wenn es zu viele würden). Fotografieren Sie jeden Code, in beliebiger Reihenfolge, und führen Sie `python3 tools/decode_report.py photo1.jpg photo2.jpg …` aus (braucht `pip install zxing-cpp pillow zstandard`), um den Bericht wieder zusammenzusetzen; hängen Sie die Datei, die es schreibt, an den Fehlerbericht an.

Ein Absturz wird als Absturzdatei gespeichert, die der nächste Start meldet und zum Senden anbietet.

## Das Protokoll

*Hilfe und Info › Protokolle und Berichte* legt fest, was Pulka aufschreibt, während es läuft, mit einer Datei pro Start unter `logs/sessions/` auf der SD-Karte:

- **Aufgezeichnete Stufe**: *Fehler*, *Warnung* und *Info* (der Standard) werden immer angeboten. *Debug* (die Schritte, mit Dauer und Codes) und *Ausführlich* (jeder Austausch und jeder Wert) erscheinen bei eingeschaltetem Entwicklermodus; wird er ausgeschaltet, geht die Stufe auf *Info* zurück. Ein Fehlerbericht mit Debug ist viel leichter zu lesen.
- **Größe einer Protokolldatei** (256 KB bis 2 MB) und **Ältere Dateien behalten** (1 bis 10): Eine Datei, die ihre Größe erreicht, wird geschlossen und eine neue beginnt; die ältesten über die gewählte Anzahl hinaus werden gelöscht.
- **Aufbewahrte Berichte**, **Berichte löschen nach** und **Speicherplatz für Berichte**: wie viele Diagnoseberichte und Absturzdateien bleiben, nach Anzahl, Alter und Größe.
- **Protokoll der App öffnen** zeigt die Zeilen dieses Starts wie ein Terminal: die Uhrzeit, einen Buchstaben für die Stufe (farbig), das Modul, den Text, das Neueste unten. **Y** wählt die angezeigte Stufe, **X** das Modul; die Seitenleiste sucht, folgt den neuesten Zeilen live (und pausiert), springt zum nächsten Fehler, exportiert das Angezeigte (als CSV, JSON, XLSX oder PDF, in den Ordner `exports/` von Pulka auf der SD-Karte) oder teilt es als GitHub-Gist; **A** auf einer Zeile zeigt sie ganz.

Das Protokoll enthält nie ein Passwort, ein Token oder den Abfrageteil eines Links.

Zurück zum [README](../../README.md).
