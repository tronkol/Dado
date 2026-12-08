# DADO

Random generative instrument (JUCE 8.0.4, AU / VST3 / Standalone, macOS).
Stile UI uguale agli altri plugin (squircle, skin MOON / SMOKE / ABYSS / PAPER / RUST).

## Build
Push su GitHub: l'Action `build-macos` produce `DADO-macOS.zip` (AU + VST3 + app, universal).
Dopo averlo scaricato:

```
xattr -dr com.apple.quarantine DADO.component DADO.vst3 DADO.app
cp -R DADO.component ~/Library/Audio/Plug-Ins/Components/
cp -R DADO.vst3 ~/Library/Audio/Plug-Ins/VST3/
```
Logic: se non lo vede, `killall -9 AudioComponentRegistrar` e riapri (o rescan dal Plug-in Manager).

## Come funziona

**3 generatori per voce (8 voci)**, 16 algoritmi ciascuno. CHAOS e COLOR cambiano nome in base all'algoritmo.

| algoritmo | cosa fa |
|---|---|
| WHITE / PINK / BROWN | rumori, CHAOS = raffiche di volume casuali, TONE = scuro/chiaro |
| VELVET | treno di impulsi sull'altezza della nota; JITTER lo porta da buzz pulito a velvet noise |
| CRACKLE | click casuali che risuonano su note della scala |
| LOGISTIC | mappa logistica disegnata come forma d'onda, CHAOS la fa smettere di ripetersi |
| LORENZ | sinusoide deformata da un attrattore di Lorenz |
| RULE 30 | automa cellulare: ogni generazione e' un ciclo della forma d'onda |
| GENDY | sintesi stocastica di Xenakis, ma bloccata sull'intonazione |
| DRIFT TABLE | wavetable casuali che si trasformano in altre wavetable casuali |
| PARTIALS | 16 armoniche con ampiezze che vagano e offset inarmonici |
| STRING | corda pizzicata con eccitazione casuale e ri-pizzicate random |
| RESO NOISE | rumore in risonatori accordati su intervalli della scala |
| FM CHAOS | FM con rapporti che cambiano a caso + feedback |
| SHARDS | nuvola di grani su note della scala |
| BYTEBEAT | formule bytebeat clockate sull'altezza della nota |

**DICE** (sequencer casuale tipo Turing machine): registro fino a 32 step, LOCK decide quanto spesso uno step viene ritirato (100% = loop fisso).
DENSITY, RANGE, BASE, SWING, GATE/VEL random, CHORD (accordi di terze della scala), RATCHET.
Modi: HOST (segue il play del DAW), FREE (gira sempre), HOLD (gira solo tenendo premuto un tasto, parte da quella nota).
MIDI RND sposta a caso le note suonate. 24 scale, QUANTIZE porta tutto (anche pitch mod e drift) sulla scala.
SEED + LOCK SEED: stesso seed = stessa storia casuale a ogni play.

**MOD**: inviluppo con random per nota (ENV RND) e 4 sorgenti casuali (SMOOTH, S&H, DRUNK, LORENZ, LOGISTIC, SINE, DUST, SQUARE) verso 38 destinazioni.

**CHAIN**: 6 slot, ognuno puo' essere uno di 13 moduli, riordinabili con < > e SHUFFLE:
FILTER, SCALE RESO (risonatori che saltano su note della scala), COMB, FORMANT, DRIVE (tanh/hard/fold/rect), CRUSH, RING (salta tra note della scala), DELAY (tempo che vaga a ogni ripetizione), REVERB (FDN caotico), STUTTER, WOBBLE, GATE random, SPRAY (granulare sul passato recente, intonato).

**ENTROPY** (in basso a sinistra) scala tutta la casualita': CHAOS, DRIFT, quantita' delle mod, quanto spesso il registro si ritira. 50% = come impostato.
**ROLL ALL / NUDGE / UNDO**, piu' ROLL della pagina corrente in alto.

Scope squircle: WAVE (agganciato alla nota piu' bassa che suona, fermo) o XY (immagine stereo), HOLD per congelarlo.

## Test (Linux, headless)
`cmake -B build -DDADO_BUILD_PLUGIN=OFF -DDADO_BUILD_RENDER=ON -DDADO_JUCE_DIR=...`
`DadoRender audio 12` = demo wav per ogni preset + controlli NaN/livelli/CPU + 60 roll casuali;
`DadoRender algos` = livello di ogni algoritmo; `DadoRender shots 1.5` = screenshot PNG.
