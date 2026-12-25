<!-- translated from docs/homebrew-sources.md, sha256 7db3db00d584 -->
# Homebrewbronnen

Een bron is een lijst met homebrew die iemand op een website publiceert. Pulka leest [Bivouac](https://boreale-labs.github.io/Bivouac/) vanaf de eerste start: de index van het Boréale-project, die elk bestand in de lijst opent en zegt wat erin zit. Je kunt andere bronnen in hetzelfde formaat toevoegen. Er is geen bibliotheekserver voor nodig.

## Waar ze staan

Kies **Homebrew** in de **Catalogus** en de **Bibliotheek**. De homebrew van je servers en van je bronnen staat naast elkaar; de eerste knop houdt er maar één over, de volgende een categorie. De naam van de bron staat bij elke homebrew die niet van Bivouac komt. Dezelfde homebrew in twee bronnen heeft twee regels: het zijn twee bestanden.

De volgorde is het kwaliteitsniveau, het beste eerst: Top, Kam, Pad, Dal. **Sorteren en filteren** heeft de andere.

## Voor je installeert

Homebrew kan alles doen op de console. De pagina noemt eerst de bekende risico's, het ernstigste bovenaan, elk met hoe je je beschermt. Voor de installatie worden ze nog eens genoemd.

| Wat er staat | Wat het betekent |
|---|---|
| Brickrisico | Het kan voorkomen dat de console start. Pulka vraagt het een tweede keer, door een knop ingedrukt te houden. |
| Veiligheidsrisico | Het opent de console of haar gegevens voor anderen. |
| Crashrisico | Het kan vastlopen of stoppen, of is gemaakt voor een andere systeemversie. |
| Risico's niet bekeken | Niemand heeft gekeken. Dat is geen slecht teken en geen belofte. |
| Geen bekend risico | Iemand heeft gezocht en niets gevonden. Dat is geen belofte. |

## Installeren en bijwerken

Het bestand komt van de pagina van de maker. Pulka vergelijkt de grootte en de SHA-256 met wat de bron opgeeft voordat er iets geschreven wordt, en installeert niets als ze verschillen. Wat een homebrew nodig heeft, wordt erbij aangeboden. Een instellingenbestand dat al in `sd:/config/` staat, wordt nooit overschreven. Een pad buiten `sd:/switch/` en `sd:/config/` wordt eerst getoond. Een bestand dat Pulka niet kan openen (een `.7z`) is aan jou: de pagina opent als QR-code.

- **Updates** komen uit de bron waaruit de homebrew is geïnstalleerd, nooit uit een andere. **Alles bijwerken** neemt die van de servers en de bronnen.
- **Herstarten**: homebrew die met de console start, werkt na een herstart. Pulka zegt het.
- **Niet meer in de bron**: het blijft op de SD-kaart en werkt nog, zonder updates.
- **Met de hand geïnstalleerd**: Pulka herkent precies het bestand van een bron en kan de **updates volgen**. Als alleen de naam klopt, vraagt het voordat het iets vervangt.
- **Niet meer onderhouden**: de pagina zet de vervangers bovenaan, de best beoordeelde eerst.

## Je bivak, tussen de telefoon en de console

"Mijn bivak" is de lijst met homebrew die je op de site van Bivouac bewaart. In het menu van de homebrew geeft **Mijn Bivouac-bivak** die in beide richtingen door met een QR-code.

- **Naar de telefoon sturen**: de code bevat de homebrew die hier geïnstalleerd is en die Bivouac kent. Scan hem, en Bivouac opent ze op de telefoon. Vanaf zo'n negentig homebrew bevat de code alleen de eerste, en het scherm zegt dat.
- **Van de telefoon ontvangen**: scan de code en bevestig op de telefoon. Die moet op hetzelfde lokale netwerk zitten. De console toont dan wat er is aangekomen, met de risico's van elk. Niets is aangevinkt: jij kiest, daarna volgen dezelfde vragen als bij elke installatie; een brickrisico wordt twee keer bevestigd.

Om te ontvangen luistert Pulka alleen op het lokale netwerk zolang dat scherm open is, hooguit vijf minuten, voor één bivak en met een code die elke keer willekeurig is. Het neemt er alleen een lijst met namen uit. Die verbinding is niet versleuteld: iemand op hetzelfde netwerk zou die namen kunnen lezen.

## Een bron toevoegen

*Verbindingen › Homebrewbronnen › Een bron toevoegen* neemt een `https://`-adres. Pulka leest het en toont de naam en de site voordat je akkoord gaat. Bivouac controleert niets van andere bronnen: voeg alleen die van mensen toe die je vertrouwt.

Elke bron kan worden uitgezet, opnieuw gelezen of verwijderd; Bivouac alleen uitgezet. Pulka leest een bron hoogstens één keer per dag en bewaart de laatste kopie voor als ze niet antwoordt. Zegt een bron dat ze verhuisd is, dan vraagt Pulka het voordat het volgt. De lijst staat in `sd:/config/pulka/sources.json`.

## Een bron publiceren

Een bron bestaat uit een paar JSON-bestanden op een willekeurige website: [het formaat](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) is open. Pulka toont niets dat piraterij dient en installeert zichzelf nooit uit een bron.
