<!-- translated from docs/servers.md, sha256 50ed6be1a85b -->
# Bibliotheksserver

Pulka installiert von einem Bibliotheksserver, den Sie selbst betreiben, auf einem Computer oder einem NAS, und der [Lantern](https://lantern.boreale.dev) spricht: Es liest den Katalog des Servers und lädt dann die Pakete von dort herunter, jedes geprüft gegen die Größe und die SHA-256, die der Server angekündigt hat. Bis zu 16 Server können gespeichert werden, jeder mit seiner eigenen Adresse.

Lantern ist das einzige Protokoll, das Pulka spricht. Ein Server, der ein anderes spricht (AeroFoil, Ownfoil, ein JSON-Index, das von Tinfoil), braucht eine Bridge, die ihn als Lantern bereitstellt: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

Pulka sendet keine Kennung der Konsole an einen Server.

## Einen Server hinzufügen

**Server hinzufügen**, auf *Start* und im *Katalog*, solange es noch keinen Server gibt, danach über die Pille **Server** des *Katalogs*:

- **Name**: so, wie der Katalog ihn zeigt.
- **In diesem Netzwerk** und **Über das Internet**: die `https://`-Adressen des Servers, mindestens eine davon. Nur `https://`: Der Katalog und die Pakete müssen über eine verifizierte Verbindung kommen.
- **Verwendete Adresse**: **Automatisch** nimmt die Netzwerkadresse, wenn der Server dort antwortet, sonst die Internetadresse; oder immer eine von beiden.
- **Anmeldung**: ob diese Konsole beim Server angemeldet ist. **Speichern** startet bei einem neuen Server sofort die Anmeldung.

**In diesem Netzwerk suchen** sendet eine Discovery-Anfrage ins Netzwerk der Konsole (UDP-Port 47115) und listet die Lantern-Server auf, die antworten, damit Sie einen mit ausgefüllter Adresse hinzufügen kannst.

## Kopplung

Ein Server lässt eine Konsole erst ein, wenn eine Person auf der Seite des Servers zugestimmt hat:

1. Pulka zeigt einen QR-Code, die Adresse des Servers und einen Code, dazu den Fingerabdruck des Serverschlüssels, wenn der Server ein eigenes Zertifikat hat.
2. Scannen Sie den QR-Code mit einem Handy, oder öffnen Sie die Adresse und geben Sie dort den Code ein. Melden Sie sich an, prüfen Sie, ob der Code (und der Schlüssel) auf beiden Bildschirmen gleich ist, und lassen Sie diese Konsole dann ein.
3. Pulka wird benachrichtigt und behält, was der Server ihm gegeben hat: ein Token, gebunden an einen Schlüssel, den diese Konsole nur für diesen Server erzeugt hat. Jede Anfrage wird mit diesem Schlüssel signiert, sodass eine Kopie des Tokens allein nichts öffnet.

**Name dieser Konsole** auf demselben Bildschirm ist der Name, unter dem der Server sie aufführt: Ändern Sie ihn dort, bevor Sie zustimmen. Auf der Konsole wird nie ein Passwort eingegeben.

**Ich habe eine Einladung** kommt ohne Handy aus: Geben Sie den Code ein, den Sie von der Person bekommen haben, die den Server betreibt. Hat der Server ein eigenes Zertifikat, vergleichen Sie zuerst den angezeigten Schlüssel mit seinem: Die Einladung wird nur an den Server mit diesem Schlüssel gesendet.

Das Token und der Schlüssel liegen in `sd:/config/pulka/lantern.json`, für diese Konsole versiegelt (verschlüsselt und authentifiziert mit Schlüsseln, die aus denen der Konsole abgeleitet sind): Eine Kopie der SD-Karte öffnet anderswo nichts. *Abmelden* unter *Mein Konto* bittet den Server, den Zugang dieser Konsole zu entziehen, und löscht sie dann, was auch immer er antwortet; das Löschen des Servers oder eine neue Adresse bewirkt dasselbe. Ist der Server nicht erreichbar, sagt Pulka es: Diese Konsole bleibt in seiner Geräteliste, bis Sie sie dort entfernen.

**Sitzung geschlossen.** Wenn der Server diese Konsole nicht mehr annimmt (weil sie dort zum Beispiel aus der Geräteliste entfernt wurde), sagt Pulka, dass Ihre Sitzung geschlossen wurde, und bietet an, sich erneut anzumelden. Name, Adressen und Einstellungen des Servers bleiben erhalten.

## Ihr Konto auf dem Server

**Mein Konto**, unter der Schaltfläche **Server** im *Katalog*, wenn der Server Konten hat, oder **Diese Konsole** im Profil des Servers zeigt, was der Server über Sie sagt: Ihren Namen dort und was Sie dürfen, Ihre Geräte und Ihre letzte Aktivität, die Sie löschen können. Die Kontoseite des Servers öffnet sich per QR-Code auf Ihrem Telefon, und auch **Abmelden** ist dort. **Über diesen Server**, unter derselben Schaltfläche, zeigt die Adresse des Servers, seine Software, seinen Schlüssel und was er über sich selbst sagt.

**Nachrichten**, unter derselben Schaltfläche, wenn der Server welche annimmt: Hier schreiben Sie den Betreibern des Servers und lesen ihre Antworten und Ankündigungen. Die Glocke sagt, wenn welche ungelesen sind, und solange der Bildschirm offen ist, sucht er alle 45 Sekunden nach neuen. Es ist reiner Text: Nichts darin öffnet oder installiert etwas. Eine Nachricht, die nicht gesendet werden konnte, bleibt mit dem Grund auf dem Bildschirm und lässt sich erneut senden oder ändern; entfernen Sie eine, verschwindet sie nur aus Ihrer Ansicht. Darf diese Konsole sie noch nicht lesen, bieten die Glocke und der Bildschirm **Erneut anmelden** an. *Mein Konto* steht nach der Anmeldung auch in den *Optionen*.

**Früher angemeldet.** Bei der Anmeldung bittet Pulka den Server um den Katalog, die Cheats, die Spielstände, die Anfragen, das Konto und die Nachrichten; der Server gewährt, was er hat und dem Sie zustimmen. Pulka bittet auch darum, dort seine eigenen verschlüsselten Sicherungen ablegen zu dürfen (siehe unten). Ein Zugang bekommt später keine Rechte dazu. Eine Konsole, die sich angemeldet hat, bevor Pulka nach dem Konto fragte, funktioniert wie bisher, und die Glocke bietet **Erneut anmelden** an, um das Konto zu sehen; lassen Sie es, ändert sich sonst nichts. Nach der erneuten Anmeldung wird der alte Zugang auf dem Server entzogen. Das gilt auch für die Sicherungen: Eine Konsole, die sich angemeldet hat, bevor Pulka danach fragte, meldet sich einmal erneut an.

## Verschlüsselte Sicherungen von Pulka

Wenn der Server es anbietet und sein Betreiber es eingeschaltet hat, bewahrt **Verschlüsselte Sicherungen** (*Optionen* oder die Schaltfläche **Server** im *Katalog*) dort eine Kopie von Pulka auf: die Einstellungen, Ihre Wunschliste und die Spiele, die nicht mehr vorgeschlagen werden sollen. Sie wird auf der Konsole verschlüsselt, bevor sie gesendet wird: Der Server kann sie nicht lesen. Nie enthalten: Ihre Server und deren Zugänge, ein Schlüssel oder die Adressen, die Sie eingegeben haben (Titeldatenbanken, Zeitserver).

Beim ersten Mal bittet Pulka um Ihre Zustimmung und zeigt eine **Wiederherstellungsphrase**, die Sie auf Papier notieren; drei ihrer Gruppen werden noch einmal abgefragt. Ohne sie und ohne eine Konsole, die sie noch hat, kann niemand diese Sicherungen öffnen. Sie ist für alle Boréale-Homebrews der Konsole dieselbe: Gibt es schon eine von PlayGuard, müssen Sie nichts Neues notieren. Danach geht höchstens eine Sicherung pro Tag ab, beim Start von Pulka, wenn sich etwas geändert hat, oder sofort mit *Jetzt sichern*. Lehnt der Server eine ab, sagt es die Glocke.

Das Wiederherstellen ersetzt die Einstellungen von Pulka, die Wunschliste und die nicht vorzuschlagenden Spiele; die Server bleiben, wie sie sind. Eine Sicherung, die sich nicht vollständig öffnen lässt oder von einem neueren Pulka stammt, ändert nichts. Auf einer anderen Konsole öffnet die Wiederherstellungsphrase sie. *Sicherungen beenden* fragt, ob die auf dem Server bleiben oder gelöscht werden.

## Was ein Server anbietet

Der Katalog besteht aus den Bereichen und Spielen des Servers, mit ihren Größen und Versionen, und seiner Nachricht des Tages. Wenn der Server Titelblätter führt, fragt Pulka die der ersten 300 Spiele an: Ihr Publisher, Datum, Genres und Symbol füllen, was die Nlib API nicht kennt (ein Spiel, für das sie keine Seite hat, oder kein Netzwerk), und das Symbol erscheint in den *Downloads*. Die Seite des Spiels nutzt außerdem das breite Bild des Titelblatts als Banner, seinen Kurztext als Einleitung (der der Nlib API ersetzt ihn, wenn sie einen hat), seine Altersfreigaben und, wenn der Server es angibt, den Namen der Version neben ihrer Nummer sowie den Platz, den das Spiel nach der Installation belegt. Ein Server bietet mehr oder weniger als das an, und Pulka zeigt, was er anbietet. Sobald sein Katalog gelesen ist, hat seine Pille **Server** im *Katalog* bis zu drei weitere Zeilen und die Seite eines Spiels bis zu zwei (im *Katalog* und in der *Bibliothek* für ein Spiel dieses Servers):

- **Cheats**: die Cheats des Servers, nach Spiel und Build. **Installieren** schreibt die Datei eines Builds dorthin, wo Atmosphère sie sucht, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Alle Builds installieren** schreibt alle, und Atmosphère lädt den, der zur Version des Spiels passt. Die Codes eines Builds können angezeigt und eine Datei entfernt werden.
- **Spielstand-Sicherungen**: die Spielstände eines Benutzers (zuerst gewählt, wenn die Konsole mehrere hat) und die Kopien des Servers davon. **Diesen Spielstand jetzt sichern** sendet den Spielstand des Spiels, mit einer Notiz zur Unterscheidung; **Auf diese Konsole zurückspielen** ersetzt den Spielstand durch eine Kopie. Der Spielstand, den sie ersetzt, wird zuvor auf der SD-Karte aufbewahrt, in `sd:/config/pulka/saves/<title id>/`, und zurückgespielt, falls etwas schiefgeht. Ein Spiel muss einmal auf der Konsole gespielt worden sein, damit es einen Spielstand gibt, in den man einen zurückspielen kann.
- **Anfragen**: die Spiele, die Sie beim Server angefragt haben, und wie es um jedes steht; **Ein Spiel anfragen** findet eines anhand seines Namens in den Titeldatenbanken oder seiner Title-ID.

Was eine Person tun darf, hängt von den Scopes ab, die der Server dieser Konsole bei der Kopplung gegeben hat.

## Homebrew

Der *Katalog* listet die Homebrews auf, die ein Server für die Konsole anbietet (SPEC § 8), wenn seine Pille *Anzeigen* auf *Homebrew* steht: ihren Namen, ihre Version und ihren Autor und ob die Konsole sie hat oder ein Update. Die *Bibliothek* zeigt mit derselben Pille die Homebrews, die die Konsole hat, und *Start* bekommt eine Kachel mit der Zahl derer, die ein Update haben (auch im Badge von Start gezählt). **Installieren** holt das Paket als Ganzes, prüft seine Größe und SHA-256 gegen das, was der Server angekündigt hat, und schreibt es dann dorthin, wo das Switch-Profil es vorgibt: eine einzelne `.nro` nach `sd:/switch/<id>/<id>.nro`, ein Overlay nach `sd:/switch/.overlays/`, ein Archiv entpackt in einen eigenen Ordner. Jede Datei eines Archivs wird gegen das Manifest des Pakets geprüft, bevor eine davon an ihren Platz verschoben wird. Ein Paket, das außerhalb seiner eigenen Ordner schreibt (zum Beispiel unter `sd:/atmosphere/`), zeigt zuerst jeden Pfad und installiert nur, wenn Sie zustimmen. Ein **Aktualisieren** einer einzelnen Datei nutzt wieder, was die Kopie auf der SD-Karte schon enthält: Bietet das Paket einen Chunk-Index an (SPEC § 22), werden nur die Chunks heruntergeladen, die sich unterscheiden, jeder geprüft, und die ganze Datei wird am Ende geprüft (ein Server ohne Index oder ein Index, der nicht passt, liefert wie bisher die ganze Datei). Bietet der Server Peers an (SPEC § 19), fragt die Konsole zuerst, höchstens einmal pro Minute, die anderen gekoppelten Konsolen des Netzwerks, ob eine das Paket schon hat: Was ein Peer liefert, wird wie jeder Download Chunk für Chunk und als Ganzes geprüft, mit einer Berechtigung, die diese eine Datei nennt und nichts von den Zugangsdaten des Servers, und ein Peer, der es nicht hat oder ausfällt, wird übergangen (siehe unten für die andere Richtung). Ist die Installation fertig, sagt die Meldung, woher das Paket kam: der Peer, der es geliefert hat, oder wie wenig davon ein Update herunterladen musste. Ein **Aktualisieren** entfernt auch die Dateien, die die neue Version nicht mehr mitbringt; **Entfernen** löscht, was das Homebrew geschrieben hat, und die Ordner, die es leer hinterlassen hat. Ein **Port** (eine Engine, die neu gebaut wurde, um ein Spiel auszuführen, SPEC § 8.6) braucht Dateien aus Ihrer eigenen Kopie des Spiels: Das Menü des Ports hat **Spieldaten prüfen**, das jede nötige Datei dort sucht, wo der Eintrag es angibt (zum Beispiel unter `sd:/switch/<port>/`), sie liest und sagt, welche fehlen, jede mit dem Hinweis, wo man sie in Ihrer Kopie findet, oder ob eine Datei nur gefunden und nicht verifiziert wurde. Vom Spiel wird nie etwas heruntergeladen. Ein Eintrag, dessen Datenordner außerhalb der Orte liegt, die das Switch-Profil für Ports erlaubt, wird nicht aufgelistet. Was installiert ist, steht in `sd:/config/pulka/homebrew.json`. Mit *Downloads › Homebrews im Netzwerk teilen* an (es ist aus, bis Sie es einschalten) gibt diese Konsole auch die Homebrew-Dateien, die sie ganz von einem Server installiert hat, an die anderen gekoppelten Konsolen desselben privaten Netzwerks weiter (SPEC § 19.4): Sie beantwortet deren Suchen nach Peers und liefert eine Datei nur auf eine Anfrage, die eine kurzlebige Berechtigung des Servers trägt, den sie nennt, für diese Datei allein, und nur an Adressen Ihres eigenen Netzwerks, ein Download nach dem anderen. Sie liefert nie einen Spielstand, einen Schlüssel, ein Spiel oder eine Einstellung. Was sie bereithält, steht in `sd:/config/pulka/peers.json`.

**Einer anderen Konsole vertrauen.** Hat eine andere Konsole Ihres Netzwerks die Datei, die Sie installieren, fragt Pulka, bevor es etwas von ihr holt (SPEC § 19.6): **Ablehnen** (die Vorgabe, auch mit B: Die Datei kommt vom Server), **Einmal vertrauen** (nur diese Installation) oder **Immer vertrauen (anheften)** (ab jetzt, ohne zu fragen). Angezeigt wird der Fingerabdruck des Zertifikats, mit dem die andere Konsole antwortet: Vergleichen Sie ihn mit *Fingerabdruck dieser Konsole* unter *Optionen › Downloads* auf jener Konsole. Zeigt eine angeheftete Konsole ein anderes Zertifikat oder verschlüsselt sie ihre Verbindung nicht mehr, wird mit Angabe des Grundes erneut gefragt. Eine Konsole, die nicht sagt, wer sie ist, kann einmal genutzt, aber nie angeheftet werden. Die angehefteten Konsolen stehen unter *Optionen › Downloads › Vertrauenswürdige Konsolen*, wo Sie eine vergessen können. Eine Konsole, die ihre Dateien teilt, tut das über HTTPS mit einem auf ihr erzeugten Schlüssel, der versiegelt auf ihrer SD-Karte liegt; ihr Fingerabdruck bleibt also gleich.

**Altersbeschränkungen.** Sperren die Altersbeschränkungen der Konsole die Kommunikation mit anderen Nutzern, lehnt Pulka diesen Austausch in beide Richtungen ab: Es beantwortet keine Suche einer anderen Konsole, gibt ihr nichts, sucht selbst keine und holt nichts von einer, auch nicht von einer angehefteten. *Optionen › Downloads* und das Ende einer Installation sagen es. Der Austausch läuft von selbst wieder, solange die Beschränkungen mit der PIN der Konsole aufgehoben sind oder sobald diese ausgeschaltet ist. Lassen sich die Altersbeschränkungen nicht lesen, wird der Austausch ebenfalls abgelehnt. Ihr eigener Bibliotheksserver ist keine andere Person: Installationen von ihm, seine Spielstände und die Suche nach ihm im Netzwerk ändern sich nicht. Pulka liest diese Einstellung nur: Es ändert sie nie und fragt nie nach der PIN.

**Für Switch 1 oder Switch 2 gemacht.** Beide Konsolen nehmen `.nro`-Dateien, und eine für die andere Konsole gemachte läuft möglicherweise nicht. Bevor Pulka ein Homebrew vom Server oder von einer anderen Konsole herunterlädt, liest es den Anfang des Programms: Die Switch-2-Werkzeuge kennzeichnen dort, was sie bauen. Auf einer Switch 1 wird ein für die Switch 2 gekennzeichnetes Homebrew abgelehnt. Auf einer Switch 2 warnt Pulka vor einem, das nicht dafür gekennzeichnet ist, und Sie können es trotzdem installieren. Führt der Server dasselbe Homebrew (gleicher Name, gleicher Autor) auch für Ihre Konsole, bietet Pulka stattdessen dieses an. Die Programme in einem Archiv werden nach dem Herunterladen geprüft, bevor eine Datei an ihren Platz kommt. Sagt nichts, für welche Konsole es ist, so sagt Pulka das und rät nicht.

**Ein Paket für ein neueres System.** Sagt der Server, dass ein Paket ein neueres System als das der Konsole braucht, meldet Pulka das vor dem Download mit beiden Versionen, und Sie können es trotzdem herunterladen. Abgelehnt wird nur, wenn das Paket selbst diese Version angibt. Eine unlesbare Version wird ignoriert.

## Downloads

Ein Paket wird installiert, während es ankommt: Der Installer fragt den Server nach den Bereichen, die er braucht, jeweils eine signierte Anfrage des Clients des SDK, sodass die Installation weiterläuft, während das Paket heruntergeladen wird, und über sich hinaus keinen Platz braucht. Die Inhalte werden vom Installer beim Lesen geprüft; die SHA-256 der ganzen Datei wird nur für ein im Voraus geladenes Paket geprüft, das der Client auf die SD-Karte schreibt (ein abgebrochener Download setzt dort fort, wo er stehen blieb, wobei die Datei zuvor erneut gehasht wird) und das, sobald es vollständig ist, aus dieser Datei installiert wird.

## Zertifikate

Jede Verbindung ist HTTPS mit verifiziertem Zertifikat; keine Einstellung schaltet die Prüfung aus.

- Einem Server mit einem Zertifikat einer bekannten Autorität (zum Beispiel Let's Encrypt) wird so vertraut, wie er ist.
- Bei einem Server **in Ihrem Netzwerk** mit einem eigenen Zertifikat zeigt die Kopplung neben dem Code den Fingerabdruck seines Schlüssels. Vergleichen Sie ihn mit dem, den der Server zeigt; einmal gekoppelt, wird dem Server nur noch mit diesem Schlüssel vertraut (gepinnt).
- Wird der Server neu installiert oder bekommt er ein neues Zertifikat, zeigt er einen anderen Schlüssel: Pulka lehnt ihn ab. Wählen Sie *Diese Konsole › Abmelden* im Profil des Servers und melden Sie sich erneut an, nachdem Sie den neuen Schlüssel verglichen haben.

## Wo die Server gespeichert sind

`sd:/config/pulka/servers.json`: Name, Adressen und `uid` jedes Servers. Seine Zugangsdaten stehen in `lantern.json`, unter dieser `uid`.

Zurück zum [README](../../README.md).
