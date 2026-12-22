<!-- translated from docs/home-assistant.md, sha256 abf774118960 -->
# Home Assistant und der Boréale-Agent

PlayShelf kann [Home Assistant](https://www.home-assistant.io/) sagen, was es gerade tut: die verbleibenden Downloads, den laufenden, den freien Platz der SD-Karte. Es tut das über den **Boréale-Agent**, ein kleines Programm, das im Hintergrund der Konsole läuft und für alle Boréale-Homebrews eine Verbindung zu Ihrem MQTT-Broker hält (heute PlayGuard und PlayShelf). Jedes Homebrew steuert seine eigenen Informationen und Befehle bei; der Agent veröffentlicht die der Konsole selbst von allein.

Sie brauchen einen MQTT-Broker (die Mosquitto-App von Home Assistant genügt), die [Boréale-Integration](https://github.com/boreale-labs/boreale-ha) in Home Assistant und Atmosphère auf der Konsole (der Agent ist ein Sysmodul).

## Was in Home Assistant erscheint

- **Vom Agenten allein**, ohne ein geöffnetes Homebrew: die Hardware, der Strom, das Netzwerk und der Speicher der Konsole, ob sie online ist und wann sie zuletzt gesehen wurde, und die Benachrichtigungen der Boréale-Homebrews.
- **Mit PlayShelf**: *PlayShelf downloads left*, *PlayShelf download progress*, *PlayShelf last installed*, *PlayShelf SD card free space*, *PlayShelf downloading* und *PlayShelf download problem* sowie die Schaltfläche *Pause PlayShelf downloads*. Sie erscheinen, solange PlayShelf geöffnet ist, und werden nicht verfügbar, wenn es sich schließt. Die Schaltfläche pausiert die Warteschlange; zum Fortsetzen nehmen Sie die Konsole.
- **Mit PlayGuard**: der Jugendschutz, die Spielzeit, die Spiele und die Befehle von Home Assistant, wie seine eigene Dokumentation es sagt.

## Von PlayShelf aus einrichten

1. **Optionen › Home-Assistant-Verbindung**: Schalten Sie *Mit dem Broker verbinden* ein und geben Sie die Adresse und den Port des Brokers an, *Sichere Verbindung (TLS)*, wenn er eine nutzt, und den Benutzer und das Passwort, die er erwartet. Diese Einstellungen sind geteilt: PlayGuard und der Agent lesen dieselbe Datei (`sd:/config/boreale/link.conf`), sodass Sie sie nur einmal festlegen.
2. **Optionen › Boréale-Agent**, dann noch einmal **Boréale-Agent**: Wählen Sie **Installieren**. PlayShelf bringt eine Kopie des Agenten mit, legt sie auf die SD-Karte, startet sie und prüft, dass sie antwortet; antwortet der neue nicht, wird der vorherige wieder eingesetzt. **Mit der Konsole starten** hält ihn nach einem Neustart am Laufen.
3. Fügen Sie in Home Assistant die Boréale-Integration hinzu: Sie findet die Konsole von allein auf dem Broker.

Dieselbe Seite bietet später **Aktualisieren** an, wenn ein neuerer Agent erschienen ist, **Jetzt anhalten** oder **Jetzt starten**, **Zurück zur vorherigen Version** und **Entfernen**. Beim Stoppen oder Aktualisieren verlässt der Agent den Broker sauber, sodass Home Assistant die Konsole offline gehen sieht, statt auf ein Timeout zu warten.

## Welche Version des Agenten

Der Agent hat eigene Versionsnummern, unabhängig von denen von PlayShelf. **Jetzt prüfen** und **Jeden Tag prüfen** auf dem Bildschirm davor fragen GitHub nach seinen Releases; ohne Sie wird nichts installiert. PlayShelf bietet nur einen Agenten an, mit dem es sprechen kann. **Versionen und Kompatibilität** zeigt die letzten und sagt, wann zuerst PlayShelf aktualisiert werden muss.

Der Agent, der mit einem Entwicklungs-Build von PlayShelf kommt, kann aus einem Commit statt aus einem Release stammen: Er wird dann als `main` mit diesem Commit angezeigt. Er wird nicht von selbst aktualisiert; sobald ein neueres Release erschienen ist, installiert **Zurück zu den Releases** es.

## Den Status von PlayShelf veröffentlichen

*Optionen › Status von PlayShelf veröffentlichen (Boréale-Agent)* entscheidet, ob PlayShelf überhaupt mit dem Agenten spricht. Aus, bleibt es stumm: keine Downloads, kein freier Platz, keine Schaltfläche, und seine Entitäten werden nicht verfügbar. Der Agent und die anderen Homebrews sind nicht betroffen.

## Gut zu wissen

- Was der Agent und PlayShelf veröffentlichen, geht nur an *Ihren* Broker.
- Das Passwort des Brokers liegt in `link.conf` auf der SD-Karte im Klartext, wie die Einstellungen der anderen Homebrews. Nehmen Sie einen Benutzer, der nur die Topics dieser Konsole erreicht, und TLS, wenn der Broker es erlaubt.
- Der Agent wird von PlayShelf oder von PlayGuard installiert, je nachdem, was Sie zuerst nutzen; beide verwalten denselben.
