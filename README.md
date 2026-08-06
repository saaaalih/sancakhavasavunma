# SANCAK Hava Savunma Sistemi

TEKNOFEST Çelikkubbe Hava Savunma Sistemleri Yarışması — KARABÜK GM SANCAK takımı.

> **Oturum hafızası:** `PROJE_HAFIZA.md` (her çalışma oturumu sonunda güncellenir)
> **Fonksiyon indexleri:** `docs/index_gomulu.md`, `docs/index_beyin.md`, `docs/index_goruntu_isleme.md`

## Depo Yapısı

| Klasör | İçerik | Ortam |
|---|---|---|
| `gomulu/` | Arduino Mega aktüatör firmware'i (step motor Pulse/Dir, tetik, emniyet) | PlatformIO |
| `beyin/` | Raspberry Pi 5 combat pipeline (C++17) | CMake |
| `goruntu/` | Görüntü işleme Python prototipi (→ C++'a taşınacak) | venv + pip |
| `gcs/` | Yer kontrol istasyonu (C++ ImGui) — iskelet | CMake (planlı) |
| `ortak/` | Mega ↔ RPi ortak protokol (ProtocolDef.h + FrameParser.h) — TEK KAYNAK | header-only |
| `referans/` | Önceki dönemin kod tabanı (arkadaşın reposu + PySide6 UI prototipi) — SALT OKUNUR referans | — |
| `depo/` | KTR raporu ve dokümanlar | — |
| `docs/` | Fonksiyon indexleri | — |

## Hızlı Başlangıç

```bash
# Gömülü (PlatformIO)
cd gomulu && pio run              # derle
pio test -e native                # protokol birim testleri (donanımsız)

# Beyin (CMake)
cd beyin && cmake -B build && cmake --build build
ctest --test-dir build

# Görüntü prototip
cd goruntu && py -m venv .venv && .venv\Scripts\pip install -r requirements.txt
py src/main.py
```

## Mimari (özet)

```
[GCS / PC]  ←Ethernet→  [Beyin / RPi5]  ←USB-seri (CRC16)→  [Gömülü / Mega]
 ImGui HUD                YOLO+takip+balistik                 step Pulse/Dir
 SNK1 UDP video           durum makinesi                      tetik servosu
 SNK2 TCP telemetri       tetik KARARI burada                 donanımsal EMNİYET burada
```

Güvenlik ilkeleri: Aptal Aktüatör (Mega ateş inisiyatifi almaz), sert kodlu açı limitleri,
E-Stop donanım kesmesi, haberleşme bekçisi (300ms), CRC16 + header-resync.
