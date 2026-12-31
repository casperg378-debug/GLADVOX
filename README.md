# GLADVOX v0.2.1 — Vocal Stage (Windows x64)

Pembaruan besar dari **v0.2.0** dengan tampilan **Flat Bento Minimal**, **Searchable VST3 Browser**, **MIDI Learn**, **Safe VST3 Scan**, **Soundpad 8 Slot**, **`LIVE DECK`**, **`REC MIX`**, dan **Opening Screen logo `G` GLADMIX + audio futuristik Zephyr**.

## Apa yang Baru di v0.2.1
- **Opening Start Screen**: logo **`G`** asli GLADMIX (`assets/gladmix_logo.png`), judul **`GLADVOX`**, jargon **`TUNE YOUR VOICE. OWN YOUR LIVE.`**, bersih tanpa teks `VST3 VOCAL HOST` maupun `Noise Gate`, plus audio **`assets/gladvox_opening_futuristic.wav`** (5,0 detik, suara **Zephyr** + synth futuristik simpel).
- **UI Flat Bento Minimal (`GladvoxLookAndFeel.h`)**: tanpa sekrup/bingkai logam, 1 aksen utama cyan (`#38BDF8`), garis `1px` tajam, fader datar & bersih.
- **Tab `LIVE DECK` (1 Layar Panggung)**: status `01 GATE • OPEN` s/d `08 REVERB`, `CHOIR LOOPER`, `AUTO-CUE`, `SOUNDPAD` 4×2, dan `MIXER` 5 fader (`VOX`, `BGM`, `PAD`, `GUEST`, `MASTER`).
- **Tab `SOUNDPAD [8]`**: 8 pad (`[Q W E R / A S D F]`), **`LOAD .WAV`**, mode `ONE-SHOT / LOOP`, **`STOP ALL [ESC]`**, fader `PAD VOL`, dan `AUTO-DUCK BGM`.
- **Searchable VST3 Browser Popup (`VstBrowserPopup.h`)**: kotak `Search` instan, chip filter merk otomatis (`ALL`, `FabFilter`, `Antares`, `Nuro Audio`, `SSL`, `iZotope`, `oeksound`), dan **`RESCAN VST3 (SAFE)`** di *background thread* (UI tidak freeze).
- **Perbaikan Editor VST3**: window editor di-cache per slot + `toFront(true)` + ukuran minimum + fallback `GenericAudioProcessorEditor`.
- **Real `REC MIX`**: merekam output stereo 48 kHz / 24-bit WAV ke folder `Music/GLADVOX_Recordings/`.
- **`MIDI Learn`**: klik `MIDI LEARN` → klik kontrol → geser fader/tekan tombol di **M-Vave SMC-Mixer** (User/CC# Mode) → otomatis tersimpan di `%APPDATA%/GLADVOX/midi_map.xml`.
- **Perbaikan Encoding UTF-8 (`/utf-8`)** dan lebar kotak angka **`01 GATE` (`120.0ms`)**.
