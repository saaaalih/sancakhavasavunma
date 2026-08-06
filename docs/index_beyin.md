# INDEX — Beyin (Raspberry Pi 5 Ana Yazılım)

> Beyin katmanındaki (görüntü işleme HARİÇ — o `index_goruntu_isleme.md`'de) her modül/fonksiyonun indexi.
> **GERÇEK KOD VAR:** arkadaşın reposu `depo/SOURCE_part01-02.txt` içinde (`raspi/` klasörü).

## YENİ KOD — beyin/ (bizim yazdığımız, 2026-08-06)

| Modül | Dosyalar | Ne yapıyor |
|---|---|---|
| `ballistics` | `src/ballistics.cpp` + `include/sancak/ballistics.hpp` | Saf fonksiyonlar: `timeOfFlight`, `gravityDropM` (0.5·g·t²), `parallaxOffsetM` (zeroing'e göre işaretli), `leadOffsetPx` (hız×ToF), `metersToPixels` (pinhole). LUT taşınacak (TODO) |
| `ITransport` / `openSerialPort` | `serial_transport.{hpp,cpp}` | Bayt taşıma soyutlaması. Linux: termios raw 8N1 non-blocking; diğer platformda nullptr (testler FakeTransport kullanır) |
| `UartLink` | `uart_link.{hpp,cpp}` | Mega bağlantı yöneticisi: sendAim/sendTrigger/sendSafeLock; `poll()` Status çerçevelerini işler (megaReady/homingActive/faulted/estopped); `tick()` **keepalive** — en geç 100ms'de bir gönderim (Mega'nın 300ms bekçisini doyurur; Aim yoksa zararsız Trigger(0), aktif atış varsa Trigger(1) tazelenir). Status kesilirse 500ms'de `connected()=false` |
| `combat_types` | `include/sancak/combat_types.hpp` | CombatState (7 durum), TargetClass/Affiliation, TargetSnapshot (görü katmanı→pipeline arayüzü), GeofenceCfg (çift katman: hareket + fire_margin_deg dar atış alanı), TriggerCfg, PipelineCfg (+KTR Aşama-3 varsayılan menzil kuralları). **İşaret kuralları başlıkta:** görüntü y aşağı, tilt yukarı pozitif |
| `TriggerDiscipline` | `include/sancak/trigger_discipline.hpp` (header-only) | Sönümleme kapısı: sapma ≤15px kesintisiz 150ms → ateş onayı; sapma aşarsa sayaç sıfırlanır. FPS bağımsız (ms sayar) |
| `CombatStateMachine` | `combat_state_machine.{hpp,cpp}` | KTR 6 durum: Idle→Searching→Tracking→Engaging→Firing(500ms)→Cooldown(1000ms)→imha değerlendirmesi (hedef listede yoksa Searching, varsa Tracking). Hedef seçimi: öncelik→mesafe, dost asla; Unknown izlenir angaje edilmez; coasting hedefe ateş yok; **sönümleme sayacı angajman ANINDA başlar**. SafeLock kalıcı + locked_id temizlenir (Phantom Movement) |
| `CombatPipeline` | `combat_pipeline.{hpp,cpp}` | Orkestrasyon: link.poll → kare bekçisi (500ms) → SM → nişan çözümü (`solveAim`: piksel sapma + lead + yerçekimi düşüşü − paralaks → derece → geofence kelepçe) → sendAim/sendTrigger (atış alanı kontrolüyle) → keepalive. **KAPALI DÖNGÜ (v2):** mevcut açı = Mega'nın Status'ta bildirdiği gerçek açı (`megaPanDeg/TiltDeg`); Mega hazır değilse son komut yedek. Fire-inhibit gerçek açıya göre |
| Testler | `tests/` — **33 Catch2 testi** | balistik(5) + protokol(2) + UartLink(9) + **durum makinesi(10)** + **pipeline entegrasyon(7)**: tam angajman dizisi, dost koruması, menzil penceresi, öncelik, coasting, sönümleme sıfırlama, SafeLock kalıcılığı, geofence kelepçe, kare bekçisi, Mega E-Stop tepkisi |
| Simülasyon | `src/main.cpp` | Donanımsız demo: SimMegaTransport (100ms'de Status ok=1) + yaklaşan düşman drone senaryosu; durum geçişlerini ve atışı konsola basar |

El sıkışma deseni (pipeline döngüsü): `link.poll(now)` → `if (link.megaReady(now)) link.sendAim(...)` → `link.tick(now)`.
Mega homing'deyken Aim gönderilmez (Mega zaten yok sayar — çifte koruma). Pipeline'da Mega hazır değilse otonom angajman kapalı sayılır.

## GERÇEK KOD — arkadaşın repo'sundaki raspi/ modülleri

| Modül | Dosyalar | Ne yapıyor |
|---|---|---|
| `CombatPipeline` | `raspi/src/sancak/combat_pipeline.cpp` (~49KB, ana orkestrasyon) | `initialize()`: logger→YOLO→segmentor→aim→tracker→trigger→state machine→kamera→turret→network sırasıyla kurar. `processFrame()` (satır 318): FPS→watchdog→YOLO→IFF→tracker→segment→aim→state→FOV map→geofence→trigger→turret→network. `run()`/`stop()`, `handleNetworkCommand()` (satır 802) |
| Ağ komutları | `handleNetworkCommand` içinde | `DETECT:START/STOP`, `MODE:FULL_AUTO/MANUAL`, `OVERLAY:ON/OFF`, `FP16:ON/OFF`, `MOVE:LEFT/RIGHT/FORWARD/BACK`, `GEOFENCE:p1,p2,t1,t2`, `SET:key,val` (HSV canlı ayar), `IFF:ON/OFF,renk`, `ORDER:...` (görev zarfı) |
| `CombatStateMachine` | `raspi/include/core/combat_state_machine.hpp` (inline) | Basitleştirilmiş: geofence dışıysa→SafeLock; hedef seçimi (priority+menzil+IFF filtre); is_lost→Searching; Foe+menzilde→Engaging. `TrackedTarget`, `CombatDecision`, `Geofence.isInside()` |
| `TriggerController` | `raspi/src/sancak/trigger_controller.cpp` | FPS bağımsız tetik disiplini: aim_tolerance 15px → lock 150ms → burst 500ms → cooldown 1000ms |
| `BallisticsManager` | `raspi/src/sancak/ballistics_manager.cpp` | Paralaks (5cm offset, zeroing 10m), yerçekimi düşüşü (muzzle 90 m/s), önleme (lead), LUT interpolasyon (5/7.5/10/12.5/15m tablosu configde) |
| `AimSolver` | `raspi/src/sancak/aim_solver.cpp` | Tüm düzeltmeleri birleştirip nihai nişan noktası (raw→corrected px) üretir |
| `TurretController` | `raspi/src/turret_controller.cpp` | Seri gönderim thread'i; **iki protokol:** ASCII `<M:pan,tilt>` `<F:1>` `<S>` VE binary (PacketBuilder ile Aim/Trigger/SafeLock frame). Değişiklik olursa gönderir (delta). Linux termios; Windows'ta no-op stub |
| `SerialComm` | `raspi/src/sancak/serial_comm.cpp` | Binary CRC16 çerçeve async okuma/yazma (GenericPacket callback), `--serial-test` modu main'de |
| `PacketBuilder` | `raspi/src/protocol/PacketBuilder.cpp` + `ProtocolDef.h` | 0x55 0xAA + Type + Len + Payload + CRC16-CCITT-FALSE (big-endian CRC) frame üretimi |
| `UdpVideoStreamer` | `raspi/src/network/udp_video_streamer.cpp` | SNK1: JPEG → 1200B MTU chunk + 36B header (frame_id, timestamp_us…) |
| `TcpTelemetryServer` | `raspi/src/network/tcp_telemetry_server.cpp` | SNK2: 8B header + AimResultV1 (28B: frame_id, raw_x/y, corrected_x/y, class_id, valid) + komut satırları alma |
| `TelemetrySender` | `raspi/src/network/telemetry_sender.cpp` | Opsiyonel outbound push (config `telemetry_push_port`, 0=kapalı) |
| `ConfigManager` | `raspi/src/sancak/config_manager.cpp` (~24KB) | `sancak_config.yml` (OpenCV FileStorage) yükleme; hem `network` hem `networking` şeması |
| `Logger` | `raspi/src/sancak/logger.cpp` | `{}` placeholder formatlı seviyeli logger (SANCAK_LOG_*) |
| Watchdog | combat_pipeline içinde | Son geçerli kare >500ms eskiyse: trigger reset + tracker reset + SafeLock + sendSafeLock() |
| `main.cpp` | `raspi/src/sancak/main.cpp` | CLI: `--config --model --video(YARIM!) --display --headless --autonomous --camera --log-level --offset-x/y --serial-test` |
| Testler | `raspi/tests/` — 40 TEST_CASE (Catch2) | ballistics(5), tracker(8), network_commands(7), segmentor(5), color_filter(3), distance(3) vb. |
| CI | `.github/workflows/ci.yml` | Ubuntu: cmake preset linux-ci + ctest + clang-format --Werror + clang-tidy |

**Eksikler:** `--video` modu yarım; heartbeat kodda doğrulanmadı; Lidar gerçek sürücü yok (MockLidar var); Sentinel Watchdog (SCHED_FIFO ayrı thread) yok — kamera watchdog var.

## Sorumluluklar
Savaş durum makinesi, balistik/atış kontrol, ağ (GCS haberleşmesi), Mega'ya UART komut, Lidar okuma, güvenlik (Sentinel Watchdog, heartbeat, geofence).

## 1. Savaş Durum Makinesi (Combat State Machine)

| Durum | Tanım | Geçiş |
|---|---|---|
| BEKLEME (Idle) | 3 FPS pasif tarama | `<MODE:FULL_AUTO>` → ARAMA |
| ARAMA (Searching) | 20 FPS tam tarama | Biyometrik test (dairesellik>0.6, dışbükeylik>%85) → TAKİP |
| TAKİP (Tracking) | SORT ile fiziksel takip | IFF 5-kare oylama=DÜŞMAN → NİŞAN; 15 kare kayıp → ARAMA |
| NİŞAN (Engaging/Settling) | Balistik önleme + tetik disiplini | sapma<15px, 150ms kesintisiz → ATEŞ |
| ATEŞ/SOĞUMA | 500ms burst + 1000ms cooldown | imha teyidi: evet→ARAMA, hayır→TAKİP |
| GÜVENLİ KİLİT (SafeLock) | Motor kilidi + komut kuyruğu flush | Heartbeat 1500ms yok / Geofence ihlal / E-Stop |

## 2. Balistik Çözücü
- **Mesafe:** pinhole + Lidar füzyonu
- **Lead (önleme):** mermi ToF hesabı → hedefin gelecekteki konumuna nişan
- **Düşüş:** 0.5·g·t² yerçekimi düzeltmesi
- **Paralaks:** kamera-namlu arası 5 cm ofset düzeltmesi
- **LUT:** sahadan toplanan verilerle doğrusal interpolasyon kalibrasyonu
- **Geofence clamping:** çift katman (hareket alanı geniş, atış alanı dar); sınırda sanal duvar

## 3. Ağ Katmanı (GCS ↔ RPi)

### SNK1 — Video (UDP)
- JPEG kareler 1200 bayt parçalara bölünür (MTU chunking)
- Her pakette 36-bayt başlık: magic, frame_id, timestamp_us, chunk bilgileri…
- GCS tarafında Drop-Old reassembly (eski frame çöpe)

### SNK2 — Telemetri (TCP)
- 32-bayt packed binary struct, 20 Hz
- İçerik: hedef koordinatları, tahmini mesafe, sınıf ID, donanım durumu
- GCS'de zero-copy deserialization

### Komut Kanalı (TCP, ASCII, `\n` sonlu)
- `<MODE:FULL_AUTO>` / `<MODE:MANUAL>` — mod değişimi
- `<IFF:ON,foe_code,friend_code>` — dinamik IFF renkleri
- `<ORDER:id1,id2>` — Aşama-1 görev zarfı hedef sıralaması
- **Heartbeat:** 500ms karşılıklı; 1500ms sessizlik → SafeLock

## 4. Mega Haberleşmesi (UART/USB)
- Çerçeve: `0x55 0xAA` + payload + CRC16-CCITT
- Hatalı pakette anında ret + header-resync (parser durum makinesi)
- Komutlar: hedef açı (pan/tilt), tetik, mod; geri dönüş: enkoder pozisyonu
- Tetik güvenliği: Mega'ya sürekli akış gerekir (Aptal Aktüatör — akış kesilirse Mega tetiği kilitler)

## 5. Güvenlik / Gerçek Zaman
- **Sentinel Watchdog:** ana döngüden izole, SCHED_FIFO en yüksek öncelik; ana döngü damgası 500ms güncellenmezse kernel seviyesinde tetik kes + motor kilitle
- **Sıfır heap tahsisatı** hedefi (combat pipeline sıcak yolunda GC/alloc duraksaması yok)
- **Çekirdek izolasyonu** (isolcpus benzeri) — combat pipeline'a ayrılmış çekirdek
- **Phantom Movement Fix:** E-Stop'ta asenkron komut kuyruğu atomik flush (`std::atomic`, lock-free)
- **Termal bütçe:** çizim yok (Metadata-Streaming), 20 FPS tavan → ~60°C

## 6. Test Altyapısı (KTR'de raporlanan)
- Catch2 birim testleri (x86-64): balistik, SORT coasting, 150ms settling disiplini
- LLVM libFuzzer: UART + ağ parser fuzz (bellek sızıntısı/çökme yok, CRC ret doğrulandı)
- Fail-safe testleri: kamera kopunca 500ms'de, heartbeat kopunca 1500ms'de SafeLock

## Yazılacak Modüller (plan)
- [ ] `core` — ana döngü, durum makinesi, zamanlayıcı
- [ ] `ballistics` — lead/düşüş/paralaks/LUT (saf fonksiyonlar, birim test edilebilir)
- [ ] `net` — SNK1 UDP verici, SNK2 TCP telemetri, komut parser, heartbeat
- [ ] `uart_link` — Mega protokolü (CRC16 çerçeveleme; gömülü tarafla ORTAK kod olmalı!)
- [ ] `lidar` — UART Lidar sürücüsü
- [ ] `watchdog` — Sentinel thread
- [ ] `sim` — donanımsız simülasyon/replay modu (Windows'ta geliştirme için)
