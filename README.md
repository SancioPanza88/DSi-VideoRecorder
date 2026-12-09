# DSi VideoRecorder

Applicazione **homebrew per Nintendo DSi** per registrare video con le
fotocamere integrate della console e salvarli sulla scheda SD.

[![Build DSi VideoRecorder](https://github.com/SancioPanza88/DSi-VideoRecorder/actions/workflows/build.yml/badge.svg)](https://github.com/SancioPanza88/DSi-VideoRecorder/actions/workflows/build.yml)

> Stato: **v0.2.1** — vedi la sezione [Verifiche](#verifiche-e-limitazioni) per
> cosa è stato verificato in CI e cosa richiede un test su Nintendo DSi reale.

## Cos'è

Un videoregistratore minimale in stile videocamera digitale anni 2000:

- **schermo superiore**: anteprima in tempo reale della fotocamera
  (256×192) con overlay REC lampeggiante, timer, contatore frame,
  fotocamera attiva, qualità e stato SD;
- **schermo inferiore**: stato, spazio SD libero e pulsanti touch grandi
  (REC, STOP, CAM, PLAY, GALLERY, GEAR qualità, TRASH, BACK) realizzati
  con asset Kenney CC0 — vedi [ASSETS.md](ASSETS.md);
- registrazione **AVI/MJPEG 256×192** in `/DSiVR/VID_0001.AVI`, … su SD;
- galleria su console: elenco dei video (nome e dimensione), selezione con
  D-pad/touch ed eliminazione con conferma.

## Requisiti

- **Nintendo DSi o DSi XL reale** (le fotocamere interne esistono solo sul
  DSi; su Nintendo DS/DS Lite l'app mostra un messaggio e si ferma;
  sugli emulatori che non emulano le fotocamere DSi la preview non può
  funzionare — vedi limitazioni).
- Una **scheda SD** (FAT32 consigliato) inserita nel DSi.
- Un modo per avviare file `.nds` homebrew sulla console
  (ad es. Unlaunch/hbmenu, TWiLight Menu++ o loader equivalente).

## Installazione

1. Scarica `dsi-videorecorder.nds` dalla
   [pagina Release](../../releases) oppure dagli artefatti del workflow
   **Build DSi VideoRecorder** (vedi sotto).
2. Copia il file `.nds` sulla scheda SD (radice o cartella del tuo loader).
3. Avvia il gioco dal loader sul Nintendo DSi.

I video registrati vengono salvati automaticamente in `/DSiVR/`
nella scheda SD.

## Uso

| Azione | Touch (schermo inferiore) | Tasti fisici |
| --- | --- | --- |
| Avvia registrazione | bottone **rosso REC** | `A` |
| Ferma e salva | bottone **STOP** | `B` |
| Cambia fotocamera (interna/esterna) | bottone **CAM** | `Y` |
| Cambia qualità (BASSA 35 / MEDIA 60 / ALTA 85) | bottone **GEAR** | `X` |
| Apri/chiudi galleria | bottone **GALLERY** | `L` |
| In galleria: seleziona video | tocca una riga | `Su`/`Giù` |
| In galleria: riproduci video | bottone **PLAY** | `A` |
| In playback: pausa/riprendi | bottone **PLAY/PAUSA** | `A` o `X` |
| In galleria: elimina (doppia conferma) | bottone **TRASH** ×2 | `X` ×2 |
| Torna alla videocamera | bottone **BACK** | `B` o `L` in galleria |
| Esci dall'applicazione | — | `START` (ferma e salva l'eventuale registrazione in corso) |

Durante la registrazione, cambiare fotocamera ferma prima il file corrente
correttamente, poi attiva l'altra fotocamera.

### Formato e limiti di registrazione (v0.2.0)

- Contenitore **AVI**, flusso video **MJPEG** (ogni frame è un JPEG JFIF
  autonomo 256×192): riproducibile su PC con VLC, ffmpeg, ecc.
  **Nessuna traccia audio** in questa versione (limitazione dichiarata).
- La qualità JPEG è selezionabile (35/60/85). La registrazione si ferma
  da sola, finalizzando il file, se lo spazio SD scende sotto ~8 MB.
- Gli **fps reali** sono quelli sostenibili dall'encoder JPEG software
  sulla CPU ARM9: l'app mostra sempre frame e durata effettivi e l'header
  AVI riporta gli fps misurati. Durante la registrazione l'anteprima può
  aggiornarsi a scatti tra un frame e l'altro (la codifica occupa la CPU).
- **Riproduzione sul DSi**: inclusa dalla galleria (decoder TJpgDec).
  La cadenza di playback segue gli fps scritti nell'header AVI (con
  intervallo minimo), ma la velocità effettiva dipende dalla decodifica
  sulla CPU ARM9: su clip lunghi la riproduzione può risultare più lenta
  del tempo reale. È possibile mettere in pausa (`A`/`X`/PLAY) e tornare
  alla galleria (`B`/BACK). Solo video senza audio (come in registrazione).

## Struttura del progetto

Seguendo la struttura richiesta dal toolchain devkitPro (necessaria per
compilare correttamente i due processori della console):

```
arm7/                 core ARM7: server I2C/PXI per i sensori Aptina
  source/             aptina*.c, camera_i2c_handler.c, main.c
arm9/                 core ARM9: fotocamera, UI, registrazione, galleria
  source/             main.c, camera.c, avi_writer.c, avi_reader.c,
                      jpeg_enc.c, jpeg_dec.c, tjpgd.c (ChaN),
                      gallery.c, ui_buttons.c
include/              header condivisi e del progetto
                      (pxi_vars.h, camera.h, avi_writer.h, jpeg_enc.h,
                       gallery.h, ui_buttons.h, stb_image_write.h)
assets/
  icons/              PNG 32x32 adattati + file .grit (sprite DS)
  kenney/             PNG originali Kenney CC0 + license.txt dei pack
  icon.bmp            icona .nds (da asset Kenney video.png)
tools/host_test/      test host (non per DS): genera/verifica un AVI e ne
                      testa il playback completo (reader + decoder)
.github/workflows/    build.yml — compilazione online + host-test + release
Makefile              build dei due core e packaging .nds (ndstool)
ASSETS.md             fonti/licenze/adattamenti degli asset grafici
THIRD_PARTY_NOTICES.md riconoscimenti (codice di terze parti usato)
LICENSE               Unlicense (codice originale del progetto)
```

## Compilazione

**La compilazione ufficiale avviene solo online, su GitHub Actions.**
Nessun compilatore/SDK va installato sul PC dell'utente:

1. ogni `push` / pull request avvia il workflow **Build DSi VideoRecorder**;
2. il job `build` usa il contenitore Docker `devkitpro/devkitarm`
   (devkitARM + libnds + libfat + calico + grit/ndstool), compila core
   ARM7+ARM9 e verifica che `dsi-videorecorder.nds` sia stato generato;
3. il job `host-test` compila su Linux lo stesso `avi_writer.c` +
   `jpeg_enc.c` dell'app (con AddressSanitizer/UBSan e `-Werror` sul codice
   nostro) e verifica l'AVI prodotto in tre modi indipendenti: parser
   Python dedicato, decodifica con **ffmpeg/ffprobe**, e rilettura completa
   con `avi_reader.c`+TJpgDec (stesso percorso di playback del DSi).
   Include anche test di robustezza contro file assenti/vuoti/non-AVI,
   AVI troncati a varie percentuali e AVI con zero frame;
3b. il job `build` verifica anche la struttura interna del `.nds`
   (segmenti ARM9/ARM7 entro il file, entry point, banner con titolo/autore);
3c. il job `emulator-smoke` avvia il `.nds` compilato in **melonDS**
   (emulatore, modalità DS: lì l'app mostra correttamente il messaggio
   "richiede Nintendo DSi"); screenshot e OCR verificano che il binario
   reale parta e renda lo schermo senza crash;
4. il `.nds` viene pubblicato come **artefatto** del run;
5. su tag `v*` (push del tag o creazione Release), il job `release`
   allega il `.nds` alla GitHub Release.

Per contribuire: crea un branch/push e attendi il run verde in
https://github.com/SancioPanza88/DSi-VideoRecorder/actions

<details>
<summary>Compilazione locale (solo per sviluppatori con devkitPro già installato)</summary>

Con `DEVKITARM` già configurato nell'ambiente (non richiesto per usare
l'app né per la pipeline ufficiale):

```sh
make        # produce dsi-videorecorder.nds
make clean
```

</details>

## Verifiche e limitazioni

### Verificato automaticamente in CI (GitHub Actions)

- [x] Compilazione completa ARM7+ARM9 con devkitARM e libnds correnti.
- [x] Generazione del file `dsi-videorecorder.nds` (verificato a ogni build).
- [x] Writer AVI + encoder JPEG (codice portabile condiviso con la build DS):
      il file prodotto supera la verifica strutturale
      (`tools/host_test/verify_avi.py`): RIFF/AVI, `avih`/`strh` coerenti,
      frame `00dc` con JPEG validi (SOI/EOI, SOF0 256×192) e indice `idx1`.
- [x] Playback (stesso `avi_reader.c` + `jpeg_dec.c`/TJpgDec della build DS):
      l'host-test rilegge l'AVI di prova, decodifica tutti i frame MJPEG e
      ne verifica dimensioni (256×192), copertura completa e contenuto
      atteso del frame sintetico (rettangolo e gradiente, tolleranza JPEG).
      Fps/resa visiva del playback su DSi reale restano da verificare su
      hardware (vedi sotto).
- [x] Robustezza/memoria: gli host-test sono compilati con
      AddressSanitizer+UBSan e superano anche input ostili (file mancante,
      vuoto, testo non-AVI, AVI troncato al 10–95%, AVI con zero frame)
      senza crash né loop infiniti.
- [x] Decodifica indipendente: **ffmpeg/ffprobe** (decoder esterno al
      progetto) decodifica tutti i frame del nostro AVI MJPEG e ne
      conferma codec, dimensioni 256×192 e conteggio frame.
- [x] Struttura `.nds`: check automatico di header, segmenti ARM9/ARM7,
      entry point, tabelle FNT/FAT e banner (titolo/autore/icona).
- [x] Boot su emulatore: **melonDS** avvia il `.nds` reale in CI (Xvfb);
      lo screenshot mostra il percorso DS-mode corretto (messaggio
      "Nintendo DSi (fotocamere interne assenti)") verificato via OCR.
      Questo prova boot/rendering del binario, **non** le fotocamere:
      melonDS in CI gira senza BIOS/camera DSi reali.

### Da verificare su Nintendo DSi reale (non eseguibile in CI/emulatore)

- [ ] Funzionamento delle fotocamere interne/esterna e della preview
      (registri NDMA camera-mode documentati da GBATEK/DSiBrew e provati
      dal riferimento pubblico `Epicpkmn11/dsi-camera` su hardware reale).
- [ ] Fps reali di registrazione in funzione della qualità scelta e
      velocità di scrittura della propria scheda SD.
- [ ] Aspetto reale di overlay testuale e sprite Kenney sullo schermo.

Nessuna funzione è dichiarata funzionante su hardware senza questa verifica.
Gli emulatori disponibili non emulano le fotocamere DSi: i test su emulatore
(dimensione file, eventuale boot) **non** equivalgono a un test su console.

### Note tecniche principali

- libnds **non** espone API per le fotocamere DSi (verificato sul sorgente
  attuale di devkitPro/libnds): l'accesso avviene tramite i registri
  hardware 0x04004200+ (GBATEK/DSiBrew) lato ARM9 e i comandi I2C ai sensori
  Aptina MT9V113 lato ARM7. Vedi `THIRD_PARTY_NOTICES.md`.
- Risoluzione di registrazione 256×192: è la modalità preview del sensore
  con conversione YUV→RGB555 hardware — la più leggera e stabile per
  registrare in continuo senza esaurire la RAM. La modalità 640×480 YUV422
  nativa è prevista dal driver (`CAMRES_CAPTURE`) ma non è usata per il
  video MJPEG in questa versione.
- Memoria: buffer frame 256×192×2 + RGB888×3 + buffer JPEG dinamico;
  nessun buffer per intere registrazioni (i frame vanno in streaming su SD).

## Crediti

- **Kenney** — asset grafici CC0 (Game Icons, UI Pack): www.kenney.nl —
  vedi [ASSETS.md](ASSETS.md).
- **Pk11 / Epicpkmn11** — riferimento pubblico `dsi-camera` (Unlicense) per
  la sequenza hardware fotocamere DSi: https://github.com/Epicpkmn11/dsi-camera
- **Sean Barrett** — `stb_image_write.h` (pubblico dominio/MIT), encoder JPEG.
- **ChaN** — TJpgDec R0.03 (uso libero senza restrizioni), decoder JPEG per
  il playback: https://elm-chan.org/fsw/tjpgd/
- **devkitPro** — toolchain devkitARM, libnds, libfat, calico.
- Documentazione: GBATEK (problemkaputt.de), DSiBrew wiki.

Dettagli completi in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Roadmap

- Esplorazione fps/tecniche di acquisizione a 640×480.
- Traccia audio (microfono) se sostenibile insieme alla codifica video.
- Eventuale ottimizzazione del decoder per il playback in tempo reale.
