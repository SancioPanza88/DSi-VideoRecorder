# Asset grafici — fonti, licenze e adattamenti

Regola del progetto: **nessuna grafica creata dall'IA o disegnata con codice.**
Tutti gli elementi grafici dell'interfaccia sono asset reali scaricati online,
conservati in originale in questo repository insieme alle licenze, e adattati
solo per risoluzione/formato richiesti dall'hardware Nintendo DS (dimensioni
sprite 32×32). Il font dei testi è il font nativo della console libnds
(elemento nativo dell'interfaccia, non un asset creato per il progetto).

## Fonti scaricate (originali)

Entrambi i pack provengono dal sito ufficiale **Kenney** (https://kenney.nl),
licenza **CC0 1.0** (pubblico dominio). Gli zip originali sono stati scaricati
dai link ufficiali delle pagine dei pack; i file `license.txt` dei pack sono
conservati nelle cartelle degli originali.

| Pack | Pagina ufficiale | Licenza |
| --- | --- | --- |
| Kenney Game Icons (105 asset) | https://kenney.nl/assets/game-icons | CC0 1.0 |
| Kenney UI Pack 2.0 (430 asset) | https://kenney.nl/assets/ui-pack | CC0 1.0 |

## File originali conservati nel repo

- `assets/kenney/game-icons/PNG/White/1x/` — icone 50×50 originali:
  `video.png`, `film.png`, `stop.png`, `next.png`, `pause.png`,
  `target.png`, `trashcan.png`, `gear.png`, `previous.png`
  + `assets/kenney/game-icons/license.txt` del pack.
- `assets/kenney/ui-pack/PNG/<Colore>/Default/button_round_depth_gloss.png` —
  bottoni rotondi 64×64 originali nei colori Red, Grey, Blue, Green, Yellow
  + `assets/kenney/ui-pack/license.txt` del pack.

## Asset adattati usati in build (`assets/icons/`)

Adattamento applicato: **ridimensionamento** a 32×32 (limite dimensione
sprite DS, formato 4bpp via grit) conservando trasparenza e colori.
Nessun ridisegno: l'immagine è quella originale riscalata.

| File adattato | Origine (file originale) | Uso |
| --- | --- | --- |
| `btn_red.png` | UI Pack `Red/.../button_round_depth_gloss.png` | sfondo bottone REC |
| `btn_grey.png` | UI Pack `Grey/.../button_round_depth_gloss.png` | sfondo bottone STOP |
| `btn_blue.png` | UI Pack `Blue/.../button_round_depth_gloss.png` | sfondi CAM e GALLERY |
| `btn_green.png` | UI Pack `Green/.../button_round_depth_gloss.png` | sfondo bottone PLAY |
| `btn_yellow.png` | UI Pack `Yellow/.../button_round_depth_gloss.png` | sfondo bottone GEAR |
| `icon_target.png` | Game Icons `target.png` | simbolo REC sopra bottone rosso |
| `icon_stop.png` | Game Icons `stop.png` | simbolo STOP |
| `icon_video.png` | Game Icons `video.png` | simbolo cambio fotocamera |
| `icon_play.png` | Game Icons `next.png` | simbolo play (triangolo next) |
| `icon_pause.png` | Game Icons `pause.png` | simbolo pausa (slot PLAY, playback) |
| `icon_film.png` | Game Icons `film.png` | simbolo galleria |
| `icon_gear.png` | Game Icons `gear.png` | simbolo qualità/impostazioni |
| `icon_trash.png` | Game Icons `trashcan.png` | simbolo elimina |
| `icon_back.png` | Game Icons `previous.png` | simbolo indietro |

Ogni PNG adattato ha accanto il file `.grit` usato da grit in build
(`-m! -gB4 -pe16`: sprite 16 colori).

## Icona del file .nds

- `assets/icon.bmp` (32×32, BMP per `ndstool`): adattamento dell'icona
  originale `video.png` di Kenney Game Icons (CC0) riscalata a 32×32 su
  fondo scuro piatto. È l'icona mostrata dal loader/homebrew menu DS.

## Attribuzione

Kenney non richiede attribuzione per il CC0, ma la citiamo volentieri:
asset di Kenney (www.kenney.nl), licenza CC0 1.0
https://creativecommons.org/publicdomain/zero/1.0/
