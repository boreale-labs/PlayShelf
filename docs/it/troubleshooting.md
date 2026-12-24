<!-- translated from docs/troubleshooting.md, sha256 0d5cc33f65d4 -->
# Risoluzione dei problemi

Che cosa fare quando un catalogo non si legge, un server non si trova, un download non riesce o un gioco installato non si avvia, e come inviare un rapporto.

## Il catalogo non si legge

*Impossibile leggere il catalogo*, con il motivo:

- **il server non risponde**: controlla che sia acceso e che questa console sia connessa alla rete.
- **Accesso non effettuato**: accedi dalla domanda che Pulka pone o dal profilo del server. Vedi [Abbinamento](servers.md#abbinamento).
- **la tua sessione è stata chiusa**: il server non accetta più questa console, perché è stata tolta lì o il suo accesso è scaduto. Accedi di nuovo quando Pulka lo propone.
- **rifiutata (la chiave del server non è quella fissata)**: il server è stato reinstallato o ha ricevuto un altro certificato. Scegli *Questa console › Disconnetti* nel profilo del server e accedi di nuovo, dopo aver confrontato la nuova chiave. Vedi [Certificati](servers.md#certificati).
- **un altro server rispetto a quello che era stato abbinato**: l'indirizzo ora risponde con un altro server; controllalo, oppure abbina di nuovo.
- **il server non parla Lantern**: l'indirizzo non è quello di un server Lantern. Un server di altro tipo ha bisogno di un [bridge](https://github.com/boreale-labs/lantern-bridge).

**Rileggi**, sotto il catalogo, lo legge di nuovo dal server.

## Nessun server trovato sulla rete

*Cerca su questa rete* elenca i server che rispondono a una richiesta di individuazione sulla porta UDP 47115 (i server Lantern lo fanno). Non si trova nulla:

- il server è spento, o su un'altra rete rispetto alla console (un Wi-Fi ospiti, una sottorete diversa);
- un firewall sul computer del server blocca la porta UDP 47115;
- il server non risponde all'individuazione: aggiungilo a mano con *Aggiungi un server* e il suo indirizzo `https://`.

## Un download non riesce

Il pacchetto dice perché, con che cosa fare: vedi [Quando un download si ferma](downloads.md#quando-un-download-si-ferma).

## Un gioco installato non si avvia

- sys-patch o le sigpatch mancano, o sono più vecchie del firmware della console: aggiornali.
- Un aggiornamento o un contenuto aggiuntivo richiede un firmware più recente di quello della console.
- Manca il gioco base: un aggiornamento o un contenuto aggiuntivo da solo non si avvia. La pagina del gioco installa ciò che manca.

## Mancano nomi o icone

Un gioco noto solo dal nome del file prende il suo nome e la sua icona dal database dei titoli: *Connessioni › Informazioni sui giochi › Nomi e icone › Scarica*, poi **Aggiorna ora** di tanto in tanto. Una fonte che fallisce lo dice sotto *Fonti*, con il motivo. Un'icona ancora mancante viene da Nlib API quando la console è online e *Icone e schede dei giochi da Nlib API* è attivo; un gioco che non conosce viene richiesto di nuovo solo al riavvio di Pulka. Una fonte la cui versione è una data di oltre 45 giorni fa mostra *non aggiornato da N giorni* sulla sua riga: ha smesso di pubblicare, quindi le mancano i nomi dei giochi usciti da allora (aggiornare non serve; suppliscono Nlib API o i nomi del server).

## Inviare un rapporto

*Aiuto e info › Aiuto e diagnostica*:

- **Esporta un rapporto di diagnostica** ne salva uno sulla scheda SD, da allegare a una segnalazione di bug. Non contiene mai il numero di serie della console. Nemmeno gli indirizzi dei server: un segno sostituisce ciascuno (`<server-1>`, `<server-2>`…), anche nel registro condiviso.
- **Invia un rapporto…** lo mette in un gist segreto del tuo account GitHub e mostra il suo link con un codice QR.
- Senza alcuna rete o account, il rapporto può lasciare la console sotto forma di fotografie: in modalità sviluppatore, *Mostra il rapporto di diagnostica*, poi **R** lo mostra come codici QR (quattro per pagina, con l'inizio del log tralasciato se sarebbero troppi). Fotografa ogni codice, in qualsiasi ordine, ed esegui `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (richiede `pip install zxing-cpp pillow zstandard`) per ricomporre il rapporto; allega alla segnalazione di bug il file che scrive.

Un crash viene salvato come file di crash, che l'avvio successivo segnala e propone di inviare.

## Il registro

*Aiuto e info › Registri e rapporti* stabilisce che cosa Pulka annota mentre è in funzione, in un file per ogni avvio sotto `logs/sessions/` sulla scheda SD:

- **Livello registrato**: *Errore*, *Avviso* e *Info* (il predefinito) sono sempre offerti. *Debug* (i passaggi, con durate e codici) e *Dettagliato* (ogni scambio e ogni valore) compaiono con la modalità sviluppatore attiva; disattivandola il livello torna a *Info*. Una segnalazione di bug con Debug è molto più facile da leggere.
- **Dimensione di un file di registro** (da 256 KB a 2 MB) e **File precedenti conservati** (da 1 a 10): un file che raggiunge la sua dimensione viene chiuso e ne inizia uno nuovo; i più vecchi oltre il numero scelto vengono eliminati.
- **Rapporti da conservare**, **Elimina i rapporti dopo** e **Spazio per i rapporti**: quanti rapporti di diagnostica e file di crash restano, per numero, età e dimensione.
- **Apri il registro dell'app** mostra le righe di questo avvio come farebbe un terminale: l'ora, una lettera per il livello (a colori), il modulo, il testo, le più recenti in basso. **Y** sceglie il livello mostrato, **X** il modulo; il pannello laterale cerca, segue le righe più recenti in tempo reale (e mette in pausa), salta all'errore successivo, esporta ciò che è mostrato (in CSV, JSON, XLSX o PDF, nella cartella `exports/` di Pulka sulla scheda SD) o lo condivide come gist GitHub; **A** su una riga la mostra per intero.

Il registro non contiene mai una password, un token o i parametri di un link.

Torna al [README](../../README.md).
