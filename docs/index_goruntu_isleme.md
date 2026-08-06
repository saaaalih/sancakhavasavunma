# INDEX — Görüntü İşleme

> Görüntü işleme tarafındaki her fonksiyonun ne yaptığını anlatan index.
> **GERÇEK KOD VAR:** arkadaşın reposu `depo/SOURCE_part01-02.txt` içinde (`raspi/` klasörü).

## GERÇEK KOD — arkadaşın repo'sundaki görü modülleri

| Modül | Dosyalar | Ne yapıyor |
|---|---|---|
| `YoloDetector` | `raspi/src/sancak/yolo_detector.cpp` (~17KB) | **OpenCV DNN** ile ONNX YOLO26-Nano (`models/best.onnx`, 640px, conf 0.45, NMS 0.5); FP16 model anahtarı (`_fp16.onnx` türetme); sınıflar: drone, plane, helicopter, jet, rocket, friendly |
| `BalloonSegmentor` | `raspi/src/sancak/balloon_segmentor.cpp` | Bbox içinde HSV **turuncu** maske (H 5-25), kontur, yarıçap 8-200px, min dairesellik 0.55 → balon merkezi |
| `TargetTracker` | `raspi/src/sancak/target_tracker.cpp` (~15KB) | IoU (0.3) + merkez mesafesi (50px) fallback eşleştirme; velocity smoothing 0.7; max_lost 15 kare; min_confirm 3 kare. **SORT/Kalman DEĞİL** — basit ama test edilmiş |
| IFF | combat_pipeline içinde + config `iff:` | ROI'de HSV renk sayımı: foe_red (H 0-10), friend_blue (H 100-140); GCS'den `IFF:ON/OFF,renk` ile canlı değişim; majority voting/hysteresis dokümanda iddia ediliyor (kodda doğrulanacak) |
| `DistanceEstimator` | dosya listede yok ama test + config var (`distance:`) | Pinhole: bilinen balon çapı 0.12m + focal 600px → mesafe (3-20m sınırlı) |
| `CameraController` | `raspi/src/sancak/camera_controller.cpp` | USB/CSI kamera açma, 640×480@30, FOV 60°×45°; `openFile` (video modu) EKSİK |
| `InferenceWorker` | `raspi/src/sancak/inference_worker.cpp` | YOLO çıkarımını ayrı iş parçacığında koşturma sarmalayıcısı |
| Eski/alternatif katman | `balloon_detector.cpp`, `color_filter.cpp`, `detect_balloons.cpp` (~16KB), `motion_detector.cpp`, `shape_analyzer.cpp`, `tracking_pipeline.cpp`, `vision_system.cpp`, `main_detector.cpp` | YOLO'suz eski balon tespit hattı (renk filtre + şekil analizi + hareket tespiti). Modüler, testli; yeni pipeline'a paralel duruyor |
| Testler | `test_balloon_segmentor/color_filter/distance_estimator/motion_detector/shape_analyzer/target_tracker/tracking_pipeline` + `pc_webcam_test` | Catch2; webcam ile donanımsız test koşusu dahil |

**KTR vaadi vs gerçek kod farkları:** ONNX Runtime+XNNPACK yerine OpenCV DNN; 6D Kalman SORT yerine IoU tracker; dışbükeylik testi kodda görünmüyor (dairesellik var); dinamik odak/Lidar füzyonu yok (mock).

## Tasarlanan Pipeline (KTR, Bölüm 4.2.2)

```
Kamera (CSI, HQ 12.3MP, 8mm lens)
   → [1] YOLO26-Nano tespit (ONNX Runtime C++ / XNNPACK)
   → [2] ROI içinde balon segmentasyonu (sabit renk maskesi + geometri testleri)
   → [3] SORT takip (6D Kalman, hibrit Hungarian)
   → [4] IFF (gövde rengi dekuplajı + 5-kare çoğunluk oylaması)
   → [5] Öncelik skoru → hedef seçimi
   → çıktı: track listesi + aim point → beyin durum makinesine
```

## Modül Modül Tasarım Detayları

### 1. Tespit (Detection)
- **Model:** YOLO26-Nano, ONNX formatı; ONNX Runtime C++ API, XNNPACK ivmelendirme
- **Eğitim verisi:** Blender ile üretilmiş sentetik veri seti (her açı/ışık varyasyonu)
- YOLO hedefi renkten bağımsız geometrik kütle (maket) olarak algılar → bounding box
- FPS: ARAMA durumunda deterministik 20 FPS, BEKLEME'de 3 FPS

### 2. Balon Segmentasyonu / Aim Point
- YOLO kutusunun (ROI) içinde **sabit renkteki balon** aranır (şartname: balon renkleri sabit)
- **Dairesellik testi:** (4πA)/P² > 0.6
- **Dışbükeylik testi:** Convexity > %85
- Geçen kütlenin merkezi = nişan noktası (Aim Point)

### 3. Takip (Tracking — SORT)
- Her hedef için **6 boyutlu Kalman filtresi** (konum + hız durum vektörü)
- **Coasting:** hedef görünmese bile (occlusion) 15 kare boyunca tahmini konum sürdürülür; 15 kareyi aşarsa track düşürülür
- **Eşleştirme maliyeti:** `(1 - IoU) + 0.15 * CenterDistance` (hibrit Hungarian) — salt IoU yüksek manevrada sıfırlandığı için

### 4. IFF (Dost/Düşman Ayrımı)
- **Gövde Rengi Dekuplaj Stratejisi:** ROI içindeki balon pikselleri MASKELENIR (dışlanır), kalan gövde piksellerinde renk yoğunluğu taranır
- **Histerezis:** son 5 karenin sonuçları kuyrukta tutulur, **çoğunluk oylaması** ile karar (güneş parlaması aldatmasın diye)
- Kırmızı gövde = DÜŞMAN; Mavi/Sarı = DOST
- Renk kodları GCS'den dinamik değiştirilebilir: `<IFF:ON,foe_code,friend_code>` (model yeniden derlenmez)

### 5. Öncelik / Angajman Kabul
- Skor = f(görev zarfı sınıf önceliği [örn. Balistik Füze > İHA > F-16], YOLO güven skoru, kadrajda kalma süresi [Age Bonus])
- Aşama-3 dinamik menzil pencereleri: F-16: 10-15m, Füze/Helikopter: 5-15m, İHA: 0-15m

### 6. Mesafe Kestirimi (balistikle paylaşımlı)
- Pinhole modeli + 1D Lidar füzyonu → dinamik odak kalibrasyonu (Dynamic Focal Length)
- (Balistik hesabın kendisi beyin tarafında — bkz. `index_beyin.md`)

## KTR Test Notları
- Donanımsız test: bilgisayar kamerası + sentetik 'Üçgen'/'Yuvarlak' maketlerle segmentasyon doğrulandı
- Düşük ışıkta anlık hedef kaçırma yaşandı → revizyonla %92 uyum raporlandı
- Termal: çizim yükü RPi'den GCS'ye taşındı (Metadata-Streaming), 20 FPS sınırı ile 60°C

## Yazılacak Modüller (plan)
- [ ] `camera` — CSI kamera yakalama (libcamera), kare tamponu (zero-copy hedefli)
- [ ] `detector` — ONNX Runtime oturumu, ön/son işleme (letterbox, NMS)
- [ ] `segmentation` — HSV renk maskesi, kontur, dairesellik/dışbükeylik, aim point
- [ ] `tracker` — Kalman + SORT + hibrit Hungarian
- [ ] `iff` — balon maskeleme, gövde renk oylaması, histerezis kuyruğu
- [ ] `priority` — angajman skoru ve menzil penceresi filtresi
- [ ] Test altyapısı: video dosyası/webcam ile donanımsız çalışma modu (KTR'deki gibi)
