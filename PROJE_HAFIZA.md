# SANCAK Hava Savunma Sistemi — Proje Hafızası

> **Bu dosyanın amacı:** Her Claude oturumunun başında okunan, projenin yazılım tarafını
> toplu ve derli anlatan "geçici hafıza" dosyasıdır. **Her oturum sonunda güncellenir.**
> Detaylı fonksiyon indexleri için: `docs/index_gomulu.md`, `docs/index_goruntu_isleme.md`, `docs/index_beyin.md`

---

## 1. Proje Kimliği

- **Yarışma:** TEKNOFEST Çelikkubbe Hava Savunma Sistemleri Yarışması (2026 dönemi KTR verildi)
- **Takım:** KARABÜK GM SANCAK (Takım ID: 859579, Başvuru ID: 4870145)
- **Kullanıcının rolü:** Gömülü sistemler (embedded) tarafı
- **Mevcut hedef (2026-08-06 itibarıyla):** Projeyi revize edip **seneye tam teşkilli, hazır bir proje** haline getirmek. Gömülü, beyin (RPi) ve görüntü işleme için ayrı ortamlar + C++ kod tabanları kurulacak.

## 2. Sistem Mimarisi (KTR nihai tasarımı — 3 katman)

| Katman | Donanım | Dil/Teknoloji | Görev |
|---|---|---|---|
| **Beyin (Edge)** | Raspberry Pi 5 (4×A76, ayrı 5.1V adaptör) | Modern C++17, sıfır heap tahsisatı, çekirdek izolasyonu | Combat Pipeline: YOLO tespit, SORT takip, IFF, balistik, durum makinesi |
| **Aktüatör (Gömülü)** | Arduino Mega 2560 (+ yer istasyonunda joystick için Arduino Nano) | C/C++ (Arduino Core) | Step motor pulse üretimi, limit switch, servo tetik, güvenlik kilitleri |
| **GCS (Yer İstasyonu)** | Kontrol bilgisayarı (PC) | Rust (Tokio + Iced, Elm mimarisi) | HUD, video, telemetri, joystick/WASD girdisi |

### Donanım (KTR nihai — Şekil-3 blok şeması)
- **Motorlar:** 2× NEMA 34 kapalı çevrim (enkoderli) step motor, 8.5 N.m, 1.8°/adım, 1/16 mikro adım → 3200 adım/tur, 0.01° hassasiyet
- **Sürücüler:** Endüstriyel kapalı çevrim step sürücü, **Pulse/Dir** sinyalli (PWM değil!), 60VDC besleme
- **Güç:** 220VAC → termik sigorta → E-Stop → 60VDC trafo (motorlar); RPi ayrı 5.1V adaptör
- **Sensörler:** RPi HQ Kamera 12.3MP + 8mm lens (CSI), 1D Lidar ~40m menzil (UART), 4× limit switch (Mega'ya)
- **Tetik:** Metal dişli servo motor (Mega PWM)
- **Haberleşme:** RPi5 ↔ GCS: **Ethernet**; RPi5 ↔ Mega: **USB (seri)**; Nano ↔ PC: USB; Joystick → Nano (analog)
- **Silah:** KWA EVE-4 AEG airsoft tüfek (120 mermi şarjör, 18 RPS, 330-380 FPS)

## 3. Yazılım Alt Sistemleri (KTR'de vadedilen)

### 3.1 Görüntü İşleme (RPi5 üzerinde)
1. **Tespit:** YOLO26-Nano, ONNX Runtime C++ API + XNNPACK. Balon = ROI içinde sabit renk araması. Dairesellik (4πA/P² > 0.6) + dışbükeylik (>%85) testi → nişan merkezi (Aim Point)
2. **Takip:** SORT, 6D Kalman filtresi, 15 kare coasting (kör uçuş), hibrit Hungarian eşleştirme: `(1-IoU) + 0.15*CenterDistance`
3. **IFF:** Gövde rengi dekuplajı (balon pikselleri maskelenir, gövde rengi taranır). Son 5 kare çoğunluk oylaması (histerezis). Kırmızı=düşman, Mavi/Sarı=dost. GCS'den dinamik renk seçimi
4. **Öncelik:** Görev zarfı sınıf önceliği + YOLO güven skoru + Age Bonus formülü

### 3.2 Balistik / Atış Kontrol
- Pinhole modeli + Lidar füzyonu ile mesafe; dinamik odak kalibrasyonu
- Lead (önleme): ToF hesapla, hedefin önüne nişan al; 0.5·g·t² düşüş; 5cm kamera-namlu paralaks düzeltmesi
- Doğrusal LUT interpolasyonu (saha kalibrasyonu); Geofence yazılımsal clamping (çift katman: hareket alanı + atış alanı)
- **Tetik disiplini:** sapma < 15 px + 150 ms settling → 500 ms burst → 1000 ms cooldown → YOLO ile imha teyidi

### 3.3 Savaş Durum Makinesi (RPi5) — 6 durum
`BEKLEME (3 FPS)` → `<MODE:FULL_AUTO>` → `ARAMA (20 FPS)` → biyometrik test geçer → `TAKİP` → IFF 5-kare oylama DÜŞMAN → `NİŞAN/KİLİTLENME` → <15px & 150ms → `ATEŞ/SOĞUMA (500ms+1000ms)` → imha ise ARAMA, değilse TAKİP. Her durumdan → `GÜVENLİ KİLİT (SafeLock)`: heartbeat 1500ms kesilirse / Geofence ihlali / E-Stop.

### 3.4 Haberleşme Protokolleri
- **SNK1 (UDP, video):** JPEG, 1200 bayt MTU chunk, 36-bayt başlık (magic, frame_id, timestamp_us…), Drop-Old politikası
- **SNK2 (TCP, telemetri):** 32-bayt packed binary struct, 20 Hz, Zero-Copy deserialization
- **Komut (TCP, ASCII):** `<MODE:FULL_AUTO>`, `<IFF:ON,foe,friend>`, `<ORDER:id1,id2>`, `\n` sonlu; 500ms karşılıklı Heartbeat
- **RPi ↔ Mega (UART/USB):** 0x55 0xAA sihirli baytlar + CRC16-CCITT + header-resync durum makinesi
- **GCS girdi:** Joystick/WASD 20 Hz ControlTick sınırı

### 3.5 Güvenlik Mimarisi
- **Sentinel Watchdog:** SCHED_FIFO, ana döngü zaman damgası 500ms güncellenmezse kernel seviyesinde tetik kes + motor kilitle
- **Aptal Aktüatör Prensibi:** Mega asla ateş inisiyatifi almaz; veri akışı kesilince tetiği kilitler
- **Phantom Movement Fix:** E-Stop'ta komut kuyruğu lock-free/atomik flush (`std::atomic<bool>`)
- **Hardcoded limitler:** Hareket açıları gömülü koda sert kodlanmış; limit switch'ler donanım kesmesinde

## 4. Mevcut Kod Durumu (GERÇEK durum — rapor vaadi değil!)

### 4.A Arkadaşın kod tabanı (ANA KAYNAK — 2026-08-06'da keşfedildi)

`depo/SOURCE_part01.txt` + `SOURCE_part02.txt` (INDEX.txt ile), arkadaşın
**"Teknofest-Sancak-Hava-Savunma-Sistemi-master"** reposunun (export: 2026-03-10) düz metin dökümü.
**123 dosya: tam bir C++17 CMake monorepo.** Ayraç formatı: `FILE: yol` ... `END FILE: yol`
(scratchpad'e açma scripti mevcut; kalıcı çalışma kopyası için repo ağacına açılması kararlaştırılacak).

İçerik özeti (detaylar index dosyalarında):
- **raspi/** — Combat pipeline C++ ile BÜYÜK ORANDA YAZILMIŞ: YoloDetector (OpenCV DNN + ONNX, FP16 anahtarı),
  BalloonSegmentor (HSV turuncu), TargetTracker (IoU + merkez mesafesi; Kalman/SORT DEĞİL),
  BallisticsManager (paralaks+düşüş+önleme+LUT), AimSolver, TriggerController (15px/150ms/500ms/1000ms),
  CombatStateMachine (basitleştirilmiş: Idle/Searching/Engaging/SafeLock), CameraController, MockLidar,
  SerialComm + TurretController (ASCII **ve** binary CRC16 protokol, Linux termios; Windows no-op),
  UDP video streamer (SNK1), TCP telemetry server (SNK2 AimResultV1 28B), ConfigManager (sancak_config.yml), Logger
- **PC/** — GCS **C++ ImGui/GLFW/OpenGL** (KTR'deki Rust iddiasının aksine!): VideoReceiver (fragment reassembly),
  TelemetryClient (magic resync), App.cpp (~40KB UI), CsvLogger, ArduinoController
- **arduino/** — SADECE `Receiver/ProtocolDef.h` (0x55 0xAA + CRC16-CCITT-FALSE tablo dahil, hazır) + geliştirici notları.
  **Gerçek Mega firmware'i YOK.** Kökteki `arduino.cpp` eski servo prototipi (9600 baud, String parse, kP=0.12)
- **raspi/tests/** — 40 Catch2 TEST_CASE (balistik, tracker, segmentor, network komutları, trigger…)
- **.github/workflows/ci.yml** — Ubuntu CI: cmake preset + ctest + clang-format/clang-tidy
- **_extra/teknik_dokuman/** — arkadaşın yazdığı 12 teknik doküman (ozet, protokoller, combat_pipeline, konfigurasyon…)
- **raspi/hardware_input.py** — GPIO buton okuma (RPi.GPIO/mock), Python
- **UI.zip** — PySide6 (Qt) görev arayüzü prototipi: main_app.py + ui_design.py + 5 .ui dosyası (ana menü, manuel mod, görev 1-3). C++ GCS'den bağımsız ayrı bir deneme

**Bilinen eksik/borçlar (arkadaşın kendi notları + benim tespitlerim):**
- `main.cpp --video` modu yarım (CameraController.openFile eksik)
- Heartbeat mekanizması kodda doğrulanmadı (kontrol edilecek); kamera watchdog 500ms VAR
- YOLO, ONNX Runtime+XNNPACK değil OpenCV DNN ile; tracker SORT/Kalman değil basit IoU
- State machine KTR'deki 6 durumun sadeleşmiş hali; Lidar gerçek sürücüsü yok (mock var)
- Gömülü taraf en zayıf halka: protokol tanımlı ama step motor firmware'i hiç yazılmamış → **bizim ana işimiz**

### 4.B Eski .ino dosyası

**`ardunanokodu_copy_20251120173255/ardunanokodu_copy_20251120173255.ino`**

⚠️ **KRİTİK UYUMSUZLUK:** Bu .ino, KTR nihai tasarımından **eski bir mimariyi** kodluyor:
- Kod: DC motor (BTS7960 tarzı RPWM/LPWM) + PID_v1 + harici enkoder + I2C ile Nano joystick
- KTR nihai: kapalı çevrim step motor + Pulse/Dir + endüstriyel sürücü, joystick GCS→Ethernet üzerinden
- Kodda CRC16/sihirli bayt YOK, limit switch YOK, servo tetik YOK, kinematik yumuşatma YOK

⚠️ **Kod derlenmez halde, bilinen buglar:** (detay: `docs/index_gomulu.md`)
1. `serialBuffer[1]` — 1 baytlık tampon ama 63 bayta kadar yazılıyor (buffer overflow)
2. `token == 'A'` — `char*` ile `char` karşılaştırması (her zaman false); `token[0]=='A'` olmalı
3. `checkManualSwitch()` içinde `||` operatörü satır ortasından bölünmüş → sözdizimi hatası
4. Enkoder ISR mantığı: A ve B kanalının ikisi de aynı naif ISR'a bağlı → yön sayımı hatalı (x2 sayım + yön çelişkisi)
5. `F` (ateş) komutu boş — hiç implement edilmemiş
6. Klasör adı "ardunanokodu" ama içerik Arduino MEGA ana kontrolcü kodu

**Görüntü işleme, beyin (RPi) ve GCS kodu depoda hiç yok** — sadece raporlarda tasarım olarak mevcut.

## 5. Dosya Envanteri

```
sancak/
├── PROJE_HAFIZA.md              ← bu dosya (her oturum güncelle!)
├── docs/
│   ├── index_gomulu.md          ← gömülü taraf fonksiyon indexi
│   ├── index_goruntu_isleme.md  ← görüntü işleme indexi
│   └── index_beyin.md           ← beyin (RPi ana yazılım) indexi
├── ardunanokodu_copy_20251120173255/
│   └── *.ino                    ← eski Mega kodu (KTR ile uyumsuz, buglu)
└── depo/                        ← raporlar
    ├── TUHgTVn51SHs9jP98QR3JO6uYgmaxIHY.pdf  ← KTR'nin TAMAMI (30 sayfa, en kapsamlı kaynak)
    ├── sancak ktr yazılım kısmı.docx          ← yazılım bölümünün uzun hali
    ├── 4.2.2 (revize).docx      ← yazılım tasarım süreci (kısa)
    ├── 4.3 (revize).docx        ← arayüzler
    ├── 4.3.3.docx               ← ⚠️ BOZUK DOSYA (zip değil, açılmıyor)
    ├── 4.4.1(.revize).docx      ← kullanım durumları
    ├── 4.4.2(revize).docx       ← mod/durum tanımları
    ├── 4.4.3.docx               ← hata senaryoları
    ├── yöntemv2.docx            ← yöntem özeti
    └── malzeme listesi.docx     ← airsoft tüfek, LiPo, şarj aleti linkleri
```

## 6. KTR Test Sonuçları (bilinmesi faydalı)
- Airsoft **tabanca** testi: 5m'de 8/10, 10m'de 4/10, 15m'de 1/10 → yetersiz → **AEG tüfeğe geçildi**
- DC motorlar yük altında tork yetersiz → **kapalı çevrim step motora geçildi**
- RPi5 termal: çizim yüküyle 80°C+ → Metadata-Streaming + 20 FPS sınırı → 60°C
- Düşük ışıkta hedef kaçırma → revizyonla %92 uyum
- Catch2 birim testleri + LLVM libFuzzer parser fuzz testleri yapıldığı raporlanıyor (kod depoda yok)

## 7. Açık Sorular / Karar Bekleyenler
- (Bu bölüm oturumlar arasında güncellenecek — kullanıcıyla tartışılan kararlar buraya işlenecek)
- [ ] Seneye hedef donanım kesinleşecek mi? (KTR nihai: Mega + step; kod: DC motor — hangisi gerçekte elde var?)
- [ ] Gömülü platform Arduino Mega mı kalacak, STM32/RP2040'a mı geçilecek?
- [ ] Ortam/derleme araçları: PlatformIO? CMake? Simülasyon stratejisi?
- [ ] GCS (Rust) bu revizyon kapsamında mı?

## 8. Oturum Günlüğü

### 2026-08-06 — Oturum 7 (Protokol v2 — kapalı döngü nişan)
- **`ProtocolDef.h` v2:** StatusPayload'a `pan_deg`/`tilt_deg` eklendi (`SANCAK_PROTO_VERSION 2`).
  Mega gerçek taret açısını (homing referanslı) 100ms'de bir bildiriyor
- **Mega:** `sendStatus` açıları `steppers.panDeg()/tiltDeg()`'den dolduruyor
- **Beyin:** `UartLink::megaPanDeg/TiltDeg` eklendi; len kontrolü v1 (3 bayt) Status'u güvenle reddediyor
- **CombatPipeline artık KAPALI DÖNGÜ:** "mevcut açı" = Mega'nın bildirdiği gerçek açı (komut değil).
  Nişan hatası taretin ulaştığı konuma göre; fire-inhibit gerçek açıya göre. Mega hazır değilse son komut yedek
- Testler 33→**35/35** (kapalı döngü nişan + v1 red testleri eklendi); Mega derlendi; simülasyon çalışıyor
- **Açık borç kapandı:** açık döngü nişan sorunu çözüldü
- Not: `referans/arkadas_repo`'daki ProtocolDef v1; tek kaynak `ortak/`

### 2026-08-06 — Oturum 6 (Combat Pipeline)
- **Beyin pipeline'ı yazıldı** (görüntü katmanından bağımsız — TargetSnapshot listesi tüketir):
  - `combat_types.hpp`: tipler + PipelineCfg::defaults() (KTR Aşama-3 menzil/öncelik kuralları)
  - `TriggerDiscipline`: 15px/150ms sönümleme kapısı (header-only, FPS bağımsız)
  - `CombatStateMachine`: KTR 6 durum + imha değerlendirmesi + SafeLock kalıcılığı;
    **bulunan tasarım hatası:** sönümleme sayacı Engaging'e girişte değil sonraki karede başlıyordu → düzeltildi
  - `CombatPipeline`: nişan çözümü (lead + 0.5gt² düşüş − paralaks, px→deg), çift katman geofence
    (hareket kelepçesi + 5° dar atış alanı fire-inhibit), 500ms kare bekçisi → SafeLock, keepalive
- Testler 16→**33/33** (durum makinesi 10 + pipeline entegrasyon 7); FakeTransport `tests/fake_transport.hpp`'ye çıkarıldı
- `main.cpp` artık donanımsız simülasyon demosu: yaklaşan drone senaryosunda IDLE→SEARCHING→TRACKING→
  ENGAGING(15m'de)→FIRING doğru sırayla gözlendi
- **Açık borç:** Mega'dan açı geri beslemesi yok (açık döngü nişan) — StatusPayload'a pozisyon eklemek
  protokol genişletmesi gerektirir (ProtocolDef.h iki tarafta birden değişmeli)

### 2026-08-06 — Oturum 5 (UartLink)
- **`ortak/protocol/StatusBits.h`** eklendi: error_code bitleri tek kaynak (Mega Safety + beyin UartLink aynı sabitleri kullanıyor)
- **Beyin `UartLink` modülü yazıldı:** ITransport soyutlaması (Linux termios / test FakeTransport),
  sendAim/Trigger/SafeLock, Status izleme (megaReady/homingActive/faulted), **100ms keepalive**
  (Mega'nın 300ms bekçisini doyurur; Aim yokken zararsız Trigger(0), atış aktifken Trigger(1) tazeleme)
- 9 yeni Catch2 testi → beyin toplam **16/16 geçti**; Mega derlemesi StatusBits sonrası doğrulandı ✅
- Kullanım deseni: `poll(now)` → `megaReady(now) && sendAim(...)` → `tick(now)`

### 2026-08-06 — Oturum 4 (homing + GitHub)
- Repo GitHub'a bağlandı ve push edildi: https://github.com/saaaalih/sancakhavasavunma (private)
- **Homing rutini yazıldı** (`gomulu/src/homing.h`): engellemesiz durum makinesi, TILT→PAN sırası,
  3 faz (hızlı yaklaş → 3° geri çekil → yavaş hassas yaklaş), eksen başına 20s timeout → FAULT
- `main.cpp`'ye sistem durum makinesi eklendi: HOMING → READY → FAULT; homing sırasında Aim/Trigger
  yok sayılır, commsLost homing'i engellemez (açılışta beyin bağlı değil); FAULT reset ister
- Status error_code yeni bitler: 0x20 = homing aktif, 0x40 = fault
- StepControl'e homing yardımcıları eklendi: runConstant*/hardStop*/mark*Deg/panSteps-tiltSteps
- Mega derleme doğrulandı ✅

### 2026-08-06 — Oturum 3 (ortam kurulumu)
- **Kararlar:** kod tabanı SIFIRDAN (arkadaşın kodu `referans/` altında salt-okunur, modüller tek tek taşınacak);
  GCS C++ ImGui devam (Rust iptal)
- **Kurulan yapı:** `gomulu/` (PlatformIO, Mega firmware iskeleti: FrameParser alıcı + AccelStepper Pulse/Dir +
  Safety + TriggerServo), `beyin/` (CMake C++17: balistik çekirdek + Catch2), `goruntu/` (Python prototip:
  HSV segmentasyon + webcam demo), `gcs/` (taşıma planı), `ortak/protocol/` (ProtocolDef.h + FrameParser.h TEK KAYNAK)
- **Doğrulama:** beyin derlendi (VS2022 + pip cmake), **7/7 Catch2 testi geçti**; Mega firmware derlendi (Flash %5)
- **Git:** repo kuruldu, ilk commit atıldı (172 dosya)
- **Bilinen sorunlar:** (1) `pio test -e native` Windows'ta gcc ister — MinGW kurulumu TODO (parser zaten beyin
  testlerinde doğrulandı; Linux CI'da da koşar). (2) `ProtocolDef.h`'teki kapsamsız `enum MsgType` isim çakıştırıyor
  (Trigger) — bu yüzden gömülü sınıf adı `TriggerServo`; ileride ortak dosya `enum class`'a geçirilebilir (RPi
  tarafıyla birlikte). (3) CMake yolu: `C:\Users\salih2\AppData\Roaming\Python\Python310\site-packages\cmake\data\bin`
- Araçlar: cmake + platformio pip ile kuruldu (`py -m platformio ...`, `py -m cmake ...`)

### 2026-08-06 — Oturum 2 (devam)
- Kullanıcı kararları: **motor = step (KTR nihai)**, **kart = Arduino Mega**, **araçlar = PlatformIO + CMake**,
  **kapsam = 4 katman + görüntü önce Python prototip + git repo kurulacak**
- **Tetik kararı:** burst/cooldown karar mantığı BEYİNDE; Mega'da yalnızca donanımsal emniyet sınırı
  (max tetik süresi + veri akışı kesilince kilit = Aptal Aktüatör)
- Arkadaşın 123 dosyalık C++ repo dökümü keşfedildi ve incelendi (bkz. Bölüm 4.A); indexler gerçek kod ile güncellendi
- Sıradaki adım: bu repoyu temel alıp almama + GCS teknolojisi kararı → ortam kurulumu

### 2026-08-06 — Oturum 1
- Tüm raporlar (KTR PDF 30 sayfa + 9 docx) ve .ino kodu okundu, proje öğrenildi
- `PROJE_HAFIZA.md` + 3 index dosyası oluşturuldu
- .ino'daki derleme hataları ve KTR uyumsuzluğu tespit edilip dokümante edildi
- Sıradaki adım: kullanıcıyla mimari kararların tartışılması → ortamların ve C++ iskeletlerinin kurulması
