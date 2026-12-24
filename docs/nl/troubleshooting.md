<!-- translated from docs/troubleshooting.md, sha256 0d5cc33f65d4 -->
# Problemen oplossen

Wat te doen als een catalogus niet kan worden gelezen, een server niet wordt gevonden, een download mislukt of een geïnstalleerde game niet start, en hoe je een rapport verstuurt.

## De catalogus kan niet worden gelezen

*De catalogus kon niet worden gelezen*, met de reden:

- **de server antwoordt niet**: controleer of hij aanstaat en of deze console met het netwerk is verbonden.
- **Niet ingelogd**: log in vanuit de vraag die Pulka stelt of het profiel van de server. Zie [Koppeling](servers.md#koppeling).
- **je sessie is gesloten**: de server accepteert deze console niet meer, omdat hij daar is verwijderd of zijn toegang is verlopen. Log opnieuw in als Pulka dat aanbiedt.
- **geweigerd (de sleutel van de server is niet de gepinde)**: de server is opnieuw geïnstalleerd of kreeg een ander certificaat. Kies *Deze console › Afmelden* in het profiel van de server en log opnieuw in, na vergelijking van de nieuwe sleutel. Zie [Certificaten](servers.md#certificaten).
- **een andere server dan die was gekoppeld**: het adres wordt nu door een andere server beantwoord; controleer het, of koppel opnieuw.
- **de server spreekt geen Lantern**: het adres is niet dat van een Lantern-server. Een server van een andere soort heeft een [bridge](https://github.com/boreale-labs/lantern-bridge) nodig.

**Opnieuw lezen**, onder de catalogus, leest hem nogmaals van de server.

## Geen server gevonden op het netwerk

*Zoeken op dit netwerk* toont de servers die antwoorden op een ontdekkingsverzoek op UDP-poort 47115 (Lantern-servers doen dat). Niets gevonden:

- de server staat uit, of op een ander netwerk dan de console (een gast-wifi, een ander subnet);
- een firewall op de computer van de server blokkeert UDP-poort 47115;
- de server antwoordt niet op ontdekking: voeg hem met de hand toe met *Server toevoegen* en zijn `https://`-adres.

## Een download mislukt

Het pakket zegt waarom, met wat je kunt doen: zie [Wanneer een download stopt](downloads.md#wanneer-een-download-stopt).

## Een geïnstalleerde game start niet

- sys-patch of sigpatches ontbreken, of zijn ouder dan de firmware van de console: werk ze bij.
- Een update of extra content heeft een nieuwere firmware nodig dan die van de console.
- De basisgame ontbreekt: een update of extra content alleen start niet. De pagina van de game installeert wat ontbreekt.

## Namen of pictogrammen ontbreken

Een game die alleen bekend is op zijn bestandsnaam, haalt zijn naam en pictogram uit de titeldatabase: *Verbindingen › Game-informatie › Namen en pictogrammen › Downloaden*, en af en toe **Nu bijwerken**. Een bron die faalt, zegt het onder *Bronnen*, met de reden. Een pictogram dat nog ontbreekt, komt van Nlib API als de console online is en *Pictogrammen en spelpagina's van Nlib API* aan staat; een game die het niet kent, wordt pas opnieuw gevraagd zodra Pulka herstart. Een bron waarvan de versie een datum van meer dan 45 dagen geleden is, toont *al N dagen niet bijgewerkt* op zijn regel: hij publiceert niets meer, dus de namen van games die sindsdien zijn uitgekomen ontbreken (bijwerken helpt niet; Nlib API of de namen van de server vullen ze aan).

## Een rapport versturen

*Hulp en info › Hulp en diagnose*:

- **Een diagnoserapport exporteren** slaat er een op de SD-kaart op, om bij een bugmelding te voegen. Het bevat nooit het serienummer van de console. Ook niet de adressen van je servers: elk wordt vervangen door een merkteken (`<server-1>`, `<server-2>`…), ook in het logboek dat je deelt.
- **Rapport versturen…** zet het in een geheime gist van je GitHub-account en toont de link ervan met een QR-code.
- Zonder enig netwerk of account kan het rapport de console verlaten als foto's: in de ontwikkelaarsmodus, *Diagnoserapport tonen*, en dan toont **R** het als QR-codes (vier per pagina, het begin van het logboek weggelaten als het er te veel zouden worden). Fotografeer elke code, in willekeurige volgorde, en voer `python3 tools/decode_report.py photo1.jpg photo2.jpg …` uit (vereist `pip install zxing-cpp pillow zstandard`) om het rapport weer samen te stellen; voeg het bestand dat het schrijft toe aan de bugmelding.

Een crash wordt opgeslagen als crashbestand, dat de volgende start meldt en aanbiedt te versturen.

## Het logboek

*Hulp en info › Logboeken en rapporten* bepaalt wat Pulka opschrijft terwijl het draait, in één bestand per start onder `logs/sessions/` op de SD-kaart:

- **Opgenomen niveau**: *Fout*, *Waarschuwing* en *Info* (de standaard) worden altijd aangeboden. *Debug* (de stappen, met hun duur en codes) en *Uitgebreid* (elke uitwisseling en elke waarde) verschijnen met de ontwikkelaarsmodus aan; zet je die uit, dan gaat het niveau terug naar *Info*. Een bugmelding met Debug is veel makkelijker te lezen.
- **Grootte van een logbestand** (256 KB tot 2 MB) en **Oudere bestanden bewaard** (1 tot 10): een bestand dat zijn grootte bereikt, wordt gesloten en er begint een nieuw; de oudste boven het gekozen aantal worden verwijderd.
- **Bewaarde rapporten**, **Rapporten verwijderen na** en **Ruimte voor rapporten**: hoeveel diagnoserapporten en crashbestanden blijven, op aantal, leeftijd en grootte.
- **Logboek van de app openen** toont de regels van deze start zoals een terminal dat zou doen: de tijd, een letter voor het niveau (in kleur), de module, de tekst, de nieuwste onderaan. **Y** kiest het getoonde niveau, **X** de module; het zijpaneel zoekt, volgt de nieuwste regels live (en pauzeert), springt naar de volgende fout, exporteert wat getoond wordt (als CSV, JSON, XLSX of PDF, in de map `exports/` van Pulka op de SD-kaart) of deelt het als GitHub-gist; **A** op een regel toont die helemaal.

Het logboek bevat nooit een wachtwoord, een token of de query van een link.

Terug naar de [README](../../README.md).
