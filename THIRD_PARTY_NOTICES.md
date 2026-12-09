# Componenti di terze parti e riconoscimenti

Il codice originale di questo repository è rilasciato sotto Unlicense
(vedi `LICENSE`). I componenti seguenti mantengono le proprie licenze.

## 1. Epicpkmn11/dsi-camera — base tecnica fotocamera DSi

- Repository: https://github.com/Epicpkmn11/dsi-camera (autore: Pk11)
- Licenza: Unlicense (pubblico dominio) — testo nel `LICENSE` di quel repo.
- Cosa è stato ripreso/adattato: la sequenza di accesso alle fotocamere DSi
  documentata da GBATEK — registri ARM9 `REG_CAM_*` e NDMA camera-mode
  (`arm9/source/camera.c`), protocollo PXI ARM9↔ARM7 (comandi in
  `include/pxi_vars.h`), driver I2C a 16 bit per il sensore Aptina MT9V113
  (`arm7/source/aptina_i2c.c`) e sequenza di inizializzazione/attivazione
  dei sensori (`arm7/source/aptina.c`, thread server in
  `arm7/source/camera_i2c_handler.c`, bootstrap ARM7 in `arm7/source/main.c`).
  Il codice è stato rinominato/riorganizzato e integrato nella nuova
  applicazione; `dsi-camera` originale salva foto PNG 640×480, questo
  progetto scrive invece video AVI MJPEG dalla modalità preview.

## 2. stb_image_write.h — encoder JPEG

- Autore: Sean Barrett. Versione vendorizzata: **v1.19**.
- Licenza: pubblico dominio / MIT (doppia licenza dichiarata nell'header
  del file stesso).
- File: `include/stb_image_write.h` (copia integrale del sorgente pubblico
  da https://github.com/nothings/stb), usato solo tramite
  `stbi_write_jpg_to_func` da `arm9/source/jpeg_enc.c`.

## 2b. TJpgDec — decoder JPEG per il playback

- Autore: ChaN. Versione vendorizzata: **R0.03** (2021), scaricata dal sito
  ufficiale https://elm-chan.org/fsw/tjpgd/ (archivio `arc/tjpgd3.zip`).
- Licenza: software libero per educazione, ricerca e sviluppo; uso,
  modifica e ridistribuzione per progetti personali o commerciali senza
  restrizioni sotto la propria responsabilità (testo ufficiale nella pagina
  del progetto e nell'header di `arm9/source/tjpgd.c`, conservato verbatim).
- File: `arm9/source/tjpgd.c`, `include/tjpgd.h` (copie integrali),
  `include/tjpgdcnf.h` (copia con `JD_FORMAT` portato da 0/RGB888 a
  1/RGB565 per il playback su DSi, come documentato nel file stesso).
  Usato tramite il wrapper `arm9/source/jpeg_dec.c`.

## 3. devkitPro — libnds, libfat, calico, devkitARM (solo CI)

- Librerie di sistema per Nintendo DS fornite dall'immagine Docker
  `devkitpro/devkitarm` in GitHub Actions (non vendorizzate nel repo):
  libnds (BSD-style, https://github.com/devkitPro/libnds), libfat
  (https://github.com/devkitPro/libfat), calico (header ARM7/ARM9/PXI) e
  tool `grit`/`ndstool`.

## 4. Asset grafici Kenney — CC0

Vedi `ASSETS.md` per l'elenco completo di file, fonti ufficiali e licenza
CC0 1.0.

## 5. Documentazione tecnica consultata (nessun codice copiato)

- GBATEK — Gameboy Advance / Nintendo DS / DSi Technical Info (Martin Korth):
  sezioni "DSi Cameras" e "DSi Aptina Camera Initialization",
  https://problemkaputt.de/gbatek.htm
- DSiBrew wiki, pagina "Cameras" (sensori Aptina MT9V113, registri
  0x04004200–0x04004214, NDMA mode 11), https://dsibrew.org/wiki/Cameras
- devkitPro organization / nds-examples (pattern di build e sprite),
  https://github.com/devkitPro
