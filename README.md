# GLADVOX v0.2.0 — Vocal Stage VST3 Host (Windows x64)

Host vokal & live stage pribadi untuk Windows berbasis **JUCE 8.0.4 + C++17**.

## Ringkasan Fitur
- **Built-in Noise Gate (`01 GATE`)**: Satu-satunya DSP bawaan di dalam aplikasi (`THR`, `ATK`, `HLD`, `REL`, `RNG`, indikator `GR` / `OPEN`, dan bypass) — *zero latency*, langsung jalan tanpa instal plugin tambahan. Tetap bisa diganti ke plugin VST3 eksternal bila diperlukan.
- **100% Eksternal VST3 untuk Slot Lainnya**:
  - `VOCAL CHAIN [8]`: `01 GATE [SER]` (Built-in / opsional VST3) → `02 TUNE [SER]` → `03 EQ [SER]` → `04 COMP [SER]` → `05 PHONE [SER • CUE 2]` → rail `PARALLEL SEND (DRY INTACT)`: `06 HARMONY [PAR • CUE 3]` → `07 DELAY [PAR]` → `08 REVERB [PAR]`.
  - `BACKING / BGM [2]`: 6 slot `BGM INSERTS` (VST3) + meter stereo `TRIG -42 dB` + `AUTO-FX & DUCKING`.
  - `MASTER BUS [2]`: 6 slot `MASTER INSERTS` (VST3) + `LOUDNESS & TRUE PEAK` (`LUFS`, `dBTP`) + `STREAM & MONITOR ROUTING` + `AUTO-GATE STREAM` + `GUEST [F10]`.
- **Header & Tab Persisten**:
  - `MC MODE [F12]`, `GUEST [F10]`, `REC MIX` (rekam `.wav` 48kHz / 24-bit), `STAGE [F11]`, tombol `⚙ / WASAPI / ASIO`.
  - Dua slider cepat `[M] VOX` dan `[M] BGM` selalu terlihat di semua tab.
- **Choir Looper 3-Layer**: `F1 • LOW [L]`, `F2 • HARM [C]`, `F3 • HIGH [R]`, `ALL SYNC [F4]`, `AUTO-ARM`, `AUTO-TRIM SILENCE`, dan `SAVE/LOAD .WAV`.
- **Auto-Cue OLED**: Timer digital, waveform timeline, prompt lirik pendek, dan simpan/muat preset `.gladcue`.
- **Driver Audio & MIDI**: Mendukung **WASAPI / DirectSound** dan **Steinberg ASIO (`JUCE_ASIO=1`)**, serta input **MIDI** (USB MIDI footswitch / controller).

## Cara Build Otomatis di GitHub Actions
1. Buat repository GitHub baru (mis. `GLADVOX`).
2. Upload seluruh isi folder ini ke branch `main`.
3. Buka tab **Actions** → workflow **Build GLADVOX Windows (x64)** akan berjalan otomatis (mengunduh **JUCE 8.0.4** via `FetchContent` dan **Steinberg ASIO SDK** resmi open-source GPLv3).
4. Setelah selesai, download artifact **`GLADVOX-v0.2.0-Windows-x64`** yang berisi `GLADVOX.exe`.

## Catatan Multi-Device Windows (BGM / Guest / Stream)
Pada Windows, 1 instance driver WASAPI umumnya hanya membuka 1 pasangan perangkat Input + Output. Untuk memisahkan `MIC IN`, `BGM CABLE`, `GUEST RETURN`, `MONITOR`, dan `STREAM OUT` secara penuh ke TikTok Live Studio, gunakan 2–3 jalur **Virtual Audio Cable** (mis. VB-Cable A+B atau Voicemeeter).

## Catatan Lisensi ASIO SDK
Workflow GitHub Actions ini menggunakan [Steinberg ASIO SDK](https://github.com/audiosdk/asio) di bawah lisensi open-source **GPLv3** (bebas biaya/royalti untuk penggunaan pribadi & open-source).
