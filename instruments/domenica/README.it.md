# Domenica Sportiva
[English guide](README.md) · [Installazione in Emuwave e mappatura dei tasti](README.md#play-in-emuwave) · [Demo audio](https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/domenica.wav)

Due squadre di cinque miniature, portieri inclusi, sul campo di **Diretta ’92**, con tribune e bandiere animate in pixel art. Ogni pezzo prende slancio, scivola sul feltro e urta gli altri pezzi. La palla rimbalza su sponde e pali. Quando supera la linea tra i pali, la rete si tende e la grafica del gol scorre sopra il campo. La partita dura 90 secondi reali, mostrati come 90 minuti sul tabellone.

## Come iniziare

Tieni premuto **HOME** e gira **SELECT**. Da computer tieni premuto **7** e usa **← / →**. Il display evidenzia la modalità. Puoi cambiare anche durante la partita.

| Modalità | Gesto e risultato |
| --- | --- |
| **MATCH** | Comandi diretti, effetti di gioco e pubblico. Le parti musicali sono mute. |
| **LIVE** | Ogni tasto laterale produce la nota e l’azione corrispondente. Puoi suonare più tasti insieme. |
| **FLOW** | Modalità iniziale. Suona liberamente e lascia che entrambe le squadre interpretino le frasi. |
| **STUDIO** | Il tempo della partita si ferma. Il display indica BPM, battuta e tracce. Le miniature si muovono a tempo con le note. Il tasto centrale accentua le due parti. |

In **FLOW** le note basse costruiscono l’azione, le medie passano il pallone, le alte attaccano. Un tocco breve agevola lo scambio, una nota tenuta in zona bassa o centrale protegge il pallone. Un accordo alza la linea. Tre note diverse in rapida successione avviano una triangolazione, un crescendo attiva il pressing. Un accento forte (velocity da 114) o un doppio tocco acuto chiede il tiro potente. Dopo una pausa la squadra arretra. Il gol dipende da contatto, traiettoria e portiere.

Le due metà suonano ciascuna da Do a Do, con due timbri indipendenti. **Split** separa anche i registri, abbassando Home e alzando Away di un’ottava.

## Tastiera in MATCH e LIVE

Ogni metà usa lo stesso ordine. Il primo tasto a sinistra comanda il portiere di **Home** e il primo dopo il tasto centrale comanda quello di **Away**. Il primo tocco avvia la partita. Il tasto centrale, o Invio sulla tastiera del computer, esegue la rimessa al centro.

| Tasto della metà | Home su computer | Away su computer | Azione |
| --- | --- | --- | --- |
| 1 | Q | Y | Portiere |
| 2 | W | U | Difesa alta |
| 3 | E | I | Difesa bassa |
| 4 | R | O | Punta alta |
| 5 | T | P | Punta bassa |
| 6 | A | H | Passaggio corto |
| 7 | S | J | Passaggio lungo |
| 8 | D | K | Tiro rasoterra |
| 9 | F | L | Tiro forte |
| 10 | G | V | Intercetto |
| 11 | Z | B | Parata |
| 12 | X | N | Avanzata |
| 13 | C | M | Rientro |

Un tocco lancia la miniatura verso la palla con l'assistenza impostata. Passaggi, tiri e intercetti partono dal pezzo più vicino alla palla e richiedono un contatto. La parata muove il portiere entro la sua zona. Avanzata e rientro spostano la formazione. L'intensità MIDI o la velocità rilevata dai tasti FM-1 cambia la forza del tocco.

## Due loop da due battute

1. Per provare senza partita, passa a **STUDIO**. Con **EDIT** scegli **HOME**. Gira **ALGORITHM** per scegliere lo strumento. Il nome evidenziato in oro indica la squadra selezionata.
2. Premi **REC** e suona a sinistra. La prima nota della parte scelta avvia la registrazione. La barra rossa indica l’avanzamento. Dopo otto pulsazioni il loop riparte. Premi REC prima della fine per lasciare il resto vuoto.
3. Premi **EDIT** fino ad **AWAY**, poi **REC** e suona a destra mentre Home continua. **BOTH** arma insieme le due tracce. Una nuova registrazione sostituisce le parti selezionate alla prima nota.
4. Suona sopra i loop, modifica i timbri o cambia modalità. Ogni traccia conserva fino a 192 note, comprese le voci degli accordi, con altezza, timbro, intensità e durata. Gli effetti e il mix restano condivisi. In MATCH puoi registrare e riascoltare cambiando modalità. La riproduzione anima i pezzi senza dare comandi alla partita.
5. Con **SEQ** regoli swing, griglia delle nuove registrazioni e livelli dei loop. Il livello zero silenzia una traccia. **SEQ + REC** cancella le tracce selezionate. **SAVE** chiude l’eventuale registrazione e salva il progetto.

## Pannello FM-1

| Comando | Funzione |
| --- | --- |
| HOME | Torna al campo. Tenuto da solo per 1,5 s apre il menu FM-1. |
| HOME + SELECT | Sceglie Match, Live, Flow o Studio. |
| HOME + REC | Nuova partita, senza cancellare i loop. |
| HOME + ARP / HOME + SCL | Stacco televisivo originale / fischio. |
| PLAY | Avvia o mette in pausa. A fine partita avvia una nuova partita. |
| EDIT | Seleziona Home, Away o Both per timbro e registrazione. Con Both i due strumenti assumono lo stesso timbro quando giri ALGORITHM. |
| ARP | Attiva l’arpeggio ascendente. Ripremi per tornare allo stile selezionato. |
| SCL | Chromatic, Major, Minor, Pentatonic, Dorian. |
| OCT− / OCT+ | Trasposizione di due ottave in entrambe le direzioni. |
| MASTER | Volume generale dell’FM-1. |

| Pagina | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| HOME | Tempo 40–200 BPM | Home Volume | Away Volume | Crowd |
| FX | Reverb | Delay | Drive | Radio |
| ENV | Attack | Decay | Sustain | Release |
| LFO | Rate | Depth | Shape | Destination |
| SEQ | Swing | Quantize | Home Loop | Away Loop |
| EDIT + SELECT | Power | Aim | Friction | Support |
| GLO | Home 1 | Home 2 | Away 1 | Away 2 |

In **GLO / TEAM KIT**, SELECT sceglie la squadra, ALGORITHM il motivo e PRESETS la coppia di divise. Le quattro manopole scorrono 20 colori ciascuna. Sono disponibili 20 motivi e 20 coppie. Premi GLO o HOME per tornare al campo. I kit restano indipendenti dalle scene musicali.

## I tre encoder fuori da TEAM KIT

Ogni encoder compie un giro in 20 scatti. **SELECT** cambia il comportamento musicale e **ALGORITHM** cambia lo strumento della squadra selezionata. **PRESETS** carica la scena completa di stile, strumenti, BPM, ambiente ed effetti. Le colonne sono elenchi indipendenti.

| Scatto | SELECT | ALGORITHM | PRESETS | Home / Away della scena |
| --- | --- | --- | --- | --- |
| 1 | CLASSIC | TRUMPET | SUNDAY AFTERNOON | TRUMPET / HAMMOND |
| 2 | CAPTAIN | TROMBONE | OPENING CREDITS | BRASS SECTION / TV STRINGS |
| 3 | DOUBLE | TUBA | FINAL RESULTS | VIBRAPHONE / ELECTRIC PIANO |
| 4 | FIFTH | BRASS SECTION | SPORTS REPORT | TROMBONE / HAMMOND |
| 5 | MAJOR | HAMMOND | ITALIAN SUMMER | TRUMPET / TV STRINGS |
| 6 | MINOR | ELECTRIC PIANO | DERBY DAY | BIG DRUM / CROWD CHOIR |
| 7 | SEVENTH | VIBRAPHONE | ULTRAS | STOMPS / SUPPORTERS |
| 8 | SUSPENDED | TV STRINGS | AWAY FANS | STADIUM HORN / CLAPS |
| 9 | MARCH | CROWD CHOIR | FULL HOUSE | SNARE / CROWD CHOIR |
| 10 | SWING | STADIUM HORN | LAST MINUTE | BIG DRUM / BRASS SECTION |
| 11 | GALLOP | REFEREE | MARCHING BAND | TUBA / TRUMPET |
| 12 | TERRACE | SUPPORTERS | HALF TIME | HAMMOND / SNARE |
| 13 | UP | BIG DRUM | VICTORY PARADE | BRASS SECTION / BIG DRUM |
| 14 | DOWN | SNARE | CUP FINAL | TV STRINGS / TRUMPET |
| 15 | BOUNCE | CLAPS | CHAMPIONS | CROWD CHOIR / BRASS SECTION |
| 16 | COUNTER | STOMPS | KITCHEN TABLE | PLASTIC / FELT |
| 17 | STACK | PLASTIC | PLASTIC LEAGUE | PLASTIC / LEATHER |
| 18 | SPLIT | FELT | RAINY SUNDAY | ELECTRIC PIANO / FELT |
| 19 | PULSE | GOALPOST | GOLDEN GOAL | GOALPOST / VIBRAPHONE |
| 20 | CALL AND RESPONSE | LEATHER | EMPTY STADIUM | REFEREE / GOALPOST |

**Stack** suona entrambi i timbri con la stessa nota. **Pulse** alterna le squadre a tempo. **Call and Response** fa rispondere l’altra squadra dopo una pulsazione. Per sentire gli stili ritmici e gli arpeggi tieni premute le note.

## Computer e MIDI

**Spazio** avvia e mette in pausa, **Maiusc + Spazio** registra. I numeri **1–0** corrispondono nell’ordine a FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ. Le frecce orizzontali controllano SELECT, quelle verticali ALGORITHM. Virgola e punto cambiano PRESETS. **− / +** spostano l’ottava.

I segnali MIDI F3–G5 (53–79) seguono l’ordine fisico del pannello. Sono disponibili Program Change 0–19, CC 7 per il livello, CC 74 per gli impatti, CC 120 e 123 per interrompere le note e i comandi di trasporto Start, Continue e Stop.

**SAVE** memorizza le impostazioni e le due tracce nella banca di Domenica. Il punteggio e le posizioni si azzerano all’avvio. Se manca un progetto 3.0 la cartuccia importa il mix e le regole della versione 2 o i valori di impatto, coda e ambiente della versione 1.

## Verifica

Da un checkout con il submodule fm1-dock e la toolchain JieLi, esegui `tools/build_instrument.sh domenica` e poi `python3 tools/build_carts.py`. Per provare la cartuccia già compilata con Node 22 o successivo, esegui `node instruments/domenica/test.mjs` dalla radice. Il test usa il motore WebAssembly e una memoria flash separata dai salvataggi personali.
