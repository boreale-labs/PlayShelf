<!-- translated from docs/home-assistant.md, sha256 abf774118960 -->
# Home Assistant e l'agente Boréale

PlayShelf può dire a [Home Assistant](https://www.home-assistant.io/) che cosa sta facendo: i download rimasti, quello in corso, lo spazio libero della scheda SD. Lo fa tramite l'**agente Boréale**, un piccolo programma che gira in background sulla console e mantiene un'unica connessione al tuo broker MQTT per ogni homebrew Boréale (oggi PlayGuard e PlayShelf). Ogni homebrew vi aggiunge le proprie informazioni e i propri comandi; l'agente pubblica da sé quelli della console.

Ti servono un broker MQTT (l'app Mosquitto di Home Assistant va bene), l'[integrazione Boréale](https://github.com/boreale-labs/boreale-ha) in Home Assistant e Atmosphère sulla console (l'agente è un sysmodule).

## Che cosa compare in Home Assistant

- **Dal solo agente**, senza alcun homebrew aperto: l'hardware, l'alimentazione, la rete e la memoria della console, se è online e quando è stata vista l'ultima volta, e le notifiche degli homebrew Boréale.
- **Con PlayShelf**: *Download PlayShelf rimasti*, *Avanzamento del download PlayShelf*, *Ultima installazione PlayShelf*, *Spazio libero della scheda SD (PlayShelf)*, *PlayShelf sta scaricando* e *Problema di download PlayShelf*, e il pulsante *Metti in pausa i download PlayShelf*. Compaiono mentre PlayShelf è aperto e diventano non disponibili quando si chiude. Il pulsante mette in pausa la coda; per riprendere, usa la console.
- **Con PlayGuard**: il filtro famiglia, il tempo di gioco, i giochi e i comandi da Home Assistant, come dice la sua documentazione.

## Configurarlo da PlayShelf

1. **Preferenze › Collegamento Home Assistant**: attiva *Connettiti al broker* e indica l'indirizzo e la porta del broker, *Connessione sicura (TLS)* se ne usa una, e l'utente e la password che si aspetta. Queste impostazioni sono condivise: PlayGuard e l'agente leggono lo stesso file (`sd:/config/boreale/link.conf`), quindi le imposti una volta sola.
2. **Preferenze › Agente Boréale**, poi di nuovo **Agente Boréale**: scegli **Installa**. PlayShelf porta con sé una copia dell'agente, la mette sulla scheda SD, la avvia e verifica che risponda; se quella nuova non risponde, viene rimessa la precedente. **Avvia con la console** la mantiene in esecuzione dopo un riavvio.
3. In Home Assistant, aggiungi l'integrazione Boréale: trova da sola la console sul broker.

La stessa pagina propone poi **Aggiorna** quando è uscito un agente più recente, **Ferma ora** o **Avvia ora**, **Torna alla versione precedente** e **Rimuovi**. Fermare o aggiornare fa lasciare il broker all'agente in modo pulito, così Home Assistant vede la console andare offline invece di aspettare un timeout.

## Quale versione dell'agente

L'agente ha i propri numeri di versione, distinti da quelli di PlayShelf. **Verifica ora** e **Verifica ogni giorno**, nella schermata precedente, chiedono a GitHub le sue release; nulla viene installato senza di te. PlayShelf propone solo un agente con cui può comunicare. **Versioni e compatibilità** elenca le ultime e dice quando bisogna aggiornare prima PlayShelf.

L'agente incluso in una build di sviluppo di PlayShelf può venire da un commit e non da una release: in quel caso appare come `main` seguito da quel commit. Non si aggiorna da solo; quando esce una release più recente, **Torna alle release** la installa.

## Pubblicare lo stato di PlayShelf

*Preferenze › Pubblica lo stato di PlayShelf (agente Boréale)* decide se PlayShelf parla o no con l'agente. Disattivato, resta in silenzio: niente download, niente spazio libero, niente pulsante, e le sue entità diventano non disponibili. L'agente e gli altri homebrew non ne sono toccati.

## Da sapere

- Ciò che l'agente e PlayShelf pubblicano va solo al *tuo* broker.
- La password del broker è conservata in `link.conf` sulla scheda SD in chiaro, come le impostazioni degli altri homebrew. Usa un utente che possa raggiungere solo i topic di questa console, e TLS quando il broker lo permette.
- L'agente è installato da PlayShelf o da PlayGuard, quello che usi per primo; entrambi gestiscono lo stesso.
