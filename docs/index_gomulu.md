# INDEX — Gömülü Sistemler (Aktüatör Katmanı)

> Gömülü taraftaki her fonksiyonun ne yaptığını anlatan index. Kod değiştikçe güncellenir.
> Mevcut tek dosya: `ardunanokodu_copy_20251120173255/ardunanokodu_copy_20251120173255.ino` (Arduino Mega hedefli)

## Mevcut Kod: ardunanokodu_copy_20251120173255.ino

**Mimari:** DC motor (RPWM/LPWM sürücü, BTS7960 tarzı) + PID_v1 kütüphanesi + quadrature enkoder + I2C'den Nano joystick + RPi'den ASCII seri komut. **KTR nihai tasarımıyla UYUMSUZ (bkz. alttaki "Hedef Mimari").**

### Pin Haritası
| Pin | Görev |
|---|---|
| 8, 9 | PAN_RPWM / PAN_LPWM (hız PWM) |
| 22, 23 | PAN_R_EN / PAN_L_EN (enable) |
| 2, 3 | PAN enkoder A/B (INT0/INT1) |
| 10, 11 | TILT_RPWM / TILT_LPWM |
| 24, 25 | TILT_R_EN / TILT_L_EN |
| 18, 19 | TILT enkoder A/B (INT5/INT4) |
| 30 | E-Stop butonu (INPUT_PULLUP, basılınca LOW) |
| 31 | Ateşleme rölesi/MOSFET |
| I2C addr 9 | Arduino Nano (joystick slave) |

### Durum Makinesi
`STATE_STARTUP → STATE_IDLE ⇄ STATE_MANUAL / STATE_AUTO → STATE_ESTOP (tek yön, reset gerekir)`

### Fonksiyonlar
| Fonksiyon | Satır | Ne yapar |
|---|---|---|
| `setup()` | 71 | Seri 115200, I2C master, pin modları, 4 enkoder kesmesi, PID başlatma (±255 limit, 10ms örnekleme), IDLE'a geçiş |
| `loop()` | 113 | Her turda: E-Stop kontrolü → PID girişlerini enkoderden güncelle → durum makinesi switch'i |
| `driveMotor(rpwm, lpwm, r_en, l_en, pidOut)` | 164 | Tek motoru sürer. \|PID\|<10 → deadzone, fren. İşarete göre ileri/geri PWM |
| `driveMotors()` | 184 | Her iki motoru pan/tilt PID çıkışlarıyla sürer |
| `stopMotors()` | 189 | Hızlı fren: Enable HIGH + PWM 0 |
| `readPanEnc()` (ISR) | 199 | Pan enkoder sayacı: A==B ise ++, değilse -- |
| `readTiltEnc()` (ISR) | 208 | Tilt enkoder sayacı (aynı mantık) |
| `readJoystickFromNano()` | 217 | 50ms'de bir I2C'den 2 bayt (X,Y) ister; 140/110 eşikleriyle setpoint'i ±50 (pan) / ±30 (tilt) kaydırır |
| `checkManualSwitch()` | 241 | IDLE'dayken joystick merkezden >20 saparsa MANUAL moda geçirir |
| `checkSerialCommands()` | 260 | RPi seri akışını `<...>` paket ayrıştırır, parseCommand'a verir |
| `parseCommand(cmd)` | 275 | `A,pan,tilt` → AUTO + setpoint; `M` → MANUAL; `F` → ateş (BOŞ, implement edilmemiş) |

### ⚠️ Bilinen Buglar (kod bu haliyle DERLENMEZ / yanlış çalışır)
1. **`serialBuffer[1]`** (satır 64): 1 baytlık dizi, ama `checkSerialCommands` 63 indekse kadar yazıyor → **buffer overflow**. `char serialBuffer[64]` olmalı.
2. **`token == 'A'`** (satır 279): `char*` pointer ile `char` karşılaştırılıyor → her zaman false. `token[0] == 'A'` veya `strcmp` olmalı. Aynısı `M` ve `F` için.
3. **`checkManualSwitch`** (satır 248-250): `||` operatörü iki satıra bölünmüş (`|` + `|`) → **sözdizimi hatası**, derlenmez.
4. **Enkoder ISR mantığı hatalı:** A ve B kanallarının İKİSİ de aynı `A==B ? ++ : --` ISR'ına bağlı. Bu mantık sadece A kanalı kesmesinde doğru; B kesmesinde yön ters okunur → pozisyon sayacı güvenilmez. Ya sadece A'ya CHANGE bağla, ya tam quadrature tablosu kullan.
5. **`F` (ateş) komutu boş** — FIRE_PIN hiç sürülmüyor.
6. **CRC yok:** KTR'de vadedilen 0x55 0xAA + CRC16-CCITT çerçeveleme kodda yok; parazitle sahte komut riski aynen duruyor.
7. **ESTOP kalıcı ama joystick ile MANUAL'e dönüşte eski setpoint duruyor** (phantom movement fix kodda yok).

## Arkadaşın Repo'sundaki Gömülü Malzeme (depo/SOURCE_part01-02.txt)

| Dosya | Ne var |
|---|---|
| `arduino/Receiver/ProtocolDef.h` | **HAZIR ve KALİTELİ:** Frame `0x55 0xAA + Type(1) + Len(1) + Payload + CRC16(2)`; MsgType: Aim(pan/tilt/distance float), Status, Trigger(fire), SafeLock; CRC16-CCITT-FALSE tablo + fonksiyonlar (seed 0xFFFF, big-endian gönderim). RPi tarafındaki `raspi/include/protocol/ProtocolDef.h` ile birebir aynı — ortak protokol dosyası zaten kurulmuş |
| `arduino/Receiver/ARDUINO_GELISTIRICI_NOTLARI.md` | Arkadaşın gömülü geliştirici için yazdığı talimatlar: CRC detayları, header-resync, 100ms paket timeout, 115200 8N1, non-blocking okuma, buffer taşma koruması |
| `arduino.cpp` (repo kökü) | ESKİ SERVO PROTOTİPİ: 9600 baud, String tabanlı ASCII parse (`TARGET:X,Y`, `MOVE:W/S/A/D`, `FIRE`), pan/tilt Servo.write, kP=0.12 oransal takip, 500ms tetik, limit clamp. Step mimarisiyle alakasız, referans olarak dursun |

⚠️ **Gerçek Mega firmware'i (ProtocolDef alıcısı + step motor sürüşü) HİÇ YAZILMAMIŞ. Gömülü tarafın ana işi bu.**
RPi tarafı `TurretController` şu an hem ASCII `<M:pan,tilt>` hem binary protokol gönderebiliyor — binary'de anlaşmak mantıklı.

## Hedef Mimari (KTR nihai — seneye yazılacak kod bunu hedefleyecek)

| Bileşen | KTR'de tanım |
|---|---|
| Motor kontrol | 2× NEMA 34 kapalı çevrim step + endüstriyel sürücü, **Pulse/Dir** sinyali (mikrosaniye hassas), 1/16 mikro adım (3200 adım/tur) |
| Kinematik yumuşatma | Oransal sönümleme (örn. kP=0.12) ile soft-stop; ham açı komutu asla direkt verilmez |
| Haberleşme | RPi ↔ Mega USB-seri; paket: `0x55 0xAA` + payload + CRC16-CCITT; hatada header-resync |
| Güvenlik | Aptal Aktüatör Prensibi (veri kesilirse tetik kilidi), limit switch kesmeleri, hardcoded açı limitleri, E-Stop yükselen kenar kesmesi |
| Tetik | Servo motor PWM (silah tetiğini fiziksel çeker) |
| Yerel manuel | Nano (joystick) — ama KTR nihai şemada joystick GCS tarafında; I2C yerel kontrol yalnızca saha testi için |

## YENİ FIRMWARE — gomulu/ (PlatformIO, 2026-08-06'da kuruldu, DERLENIYOR)

| Dosya | Sınıf/İçerik | Ne yapar |
|---|---|---|
| `platformio.ini` | env:mega (atmelavr) + env:native (birim test) | AccelStepper + Servo bağımlılıkları; `-I../ortak` ile ortak protokol |
| `src/config.h` | — | TÜM pinler, adım/derece oranları, hız/ivme, SERT açı limitleri, tetik/haberleşme emniyet süreleri. `TODO(saha)` işaretli kalibrasyon değerleri |
| `src/main.cpp` | setup/loop + handleFrame + sendStatus + **SysState (HOMING→READY→FAULT)** | Seri→FrameParser→Aim/Trigger/SafeLock işleme; açılışta homing koşar (Aim/Trigger yok sayılır, commsLost homing'i engellemez); READY'de emniyet süzgeçli normal çalışma; FAULT reset ister. Status error_code bitleri: 0x20=homing aktif, 0x40=fault |
| `src/homing.h` | `HomingController` | Engellemesiz açılış referanslama. Eksen sırası: TILT→PAN. Faz: ApproachFast (switch'e hızlı) → Backoff (bırakana + 3° geri) → ApproachSlow (150 adım/s hassas) → switch anında `mark*Deg(*_HOME_SWITCH_DEG)`. Eksen başına 20s timeout → Failed (motorlar disable). E-Stop/SafeLock → abort |
| `src/step_control.h` | `StepControl` | AccelStepper (Pulse/Dir) sarmalayıcı; `moveToDeg` (sert limit kelepçeli), `holdPosition`, `run`, açı okuma. Homing TODO |
| `src/safety.h` | `Safety` | E-Stop FALLING kesmesi (kalıcı, reset gerekir), 4x limit switch, haberleşme bekçisi (300ms → commsLost), softLock; `fireAllowed()`/`motionAllowed()`/`errorCode()` |
| `src/trigger.h` | `TriggerServo` | Servo tetik; donanımsal max 800ms basılı kalma sınırı; emniyet süzgecinden geçmeden ateş yok. (Ad `Trigger` OLAMAZ: MsgType::Trigger enumeratörüyle çakışır) |
| `test/test_protocol/test_frame_parser.cpp` | 5 Unity testi | Geçerli çerçeve, CRC ret, çöp sonrası resync, timeout reset, aşırı len ret. ⚠️ Windows'ta gcc yok → `pio test -e native` şimdilik koşmuyor (beyin Catch2 testleri aynı kodu doğruluyor) |

Ortak protokol: `ortak/protocol/ProtocolDef.h` (**v2**: StatusPayload'a pan_deg/tilt_deg açı geri beslemesi eklendi — kapalı döngü nişan için; `SANCAK_PROTO_VERSION 2`) + `ortak/protocol/FrameParser.h` (header-resync + CRC + timeout parser + buildFrame; heap yok, Arduino+PC uyumlu) + `ortak/protocol/StatusBits.h` (error_code bitleri).
⚠️ `referans/arkadas_repo`'daki ProtocolDef.h kopyası **v1**'dir (Status 3 bayt) — tek kaynak `ortak/`'tur; referans salt-okunur. Beyin, v1 Status'u len kontrolüyle güvenle reddeder (test edildi).

### Sonraki adımlar (gömülü)
- [x] Homing rutini (2026-08-06: `homing.h` — TILT→PAN, 3 fazlı, timeout korumalı)
- [ ] Limit switch'leri kesme tabanlı yap (şu an polled)
- [ ] `HOMING_DIR_*` yönleri + `*_HOME_SWITCH_DEG` açıları sahada kalibre et (`TODO(saha)`)
- [ ] Manuel mod (yerel joystick) gerekli mi karar ver — KTR nihai şemada joystick GCS'de
- [ ] Enable polaritesi + adım/derece oranı sahada doğrula (`TODO(saha)` işaretleri)
- [ ] MinGW kur → native testler Windows'ta da koşsun
