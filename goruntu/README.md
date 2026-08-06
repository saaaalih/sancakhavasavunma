# SANCAK Görüntü İşleme — Python Prototip

Amaç: algoritmaları (tespit, segmentasyon, takip, IFF) önce burada hızlıca doğrulamak,
sonra kesinleşen mantığı `beyin/` C++ tarafına taşımak.

## Kurulum

```bash
cd goruntu
py -m venv .venv
.venv\Scripts\activate      # Windows
pip install -r requirements.txt
```

## Çalıştırma

```bash
py src/main.py                 # webcam ile
py src/main.py --video test.mp4  # video dosyası ile (donanımsız test)
```

## Modüller

- `src/segmentation.py` — HSV balon segmentasyonu + dairesellik/dışbükeylik testleri
- `src/tracker.py` — IoU tabanlı takip (hedef: SORT/Kalman'a yükseltme)
- `src/main.py` — webcam/video demo döngüsü
- (planlı) `src/detector.py` — YOLO26-Nano ONNX çıkarımı
- (planlı) `src/iff.py` — gövde rengi çoğunluk oylaması

Referans C++ kodu: `../referans/arkadas_repo/raspi/` (balloon_segmentor, target_tracker vb.)
