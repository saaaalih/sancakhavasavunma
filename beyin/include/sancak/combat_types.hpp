#pragma once

#include <cstdint>
#include <map>

#include "sancak/ballistics.hpp"

// Ortak muharebe tipleri ve konfigürasyon.
//
// İşaret kuralları (TÜM beyin kodu bunlara uyar):
//  - Görüntü: x sağa artar, y AŞAĞI artar (OpenCV standardı)
//  - Pan: pozitif = sağa dönüş; Tilt: pozitif = yukarı
//  - Hedef görüntüde sağdaysa pan hatası pozitif, yukarıdaysa tilt hatası pozitif

namespace sancak {

enum class CombatState : uint8_t {
    Idle,       // otonom kapalı / bekleme
    Searching,  // hedef taranıyor
    Tracking,   // hedef seçildi, izleniyor (IFF beklenir)
    Engaging,   // düşman + menzilde: nişan + sönümleme (tetik disiplini)
    Firing,     // 500ms burst
    Cooldown,   // 1000ms zorunlu soğuma
    SafeLock,   // emniyet kilidi (kalıcı; clearSafeLock ile çıkılır)
};

const char* toString(CombatState s);

enum class TargetClass : uint8_t { Unknown, Drone, F16, Helicopter, BallisticMissile };
enum class Affiliation : uint8_t { Unknown, Friend, Foe };

// Sınıf başına angajman kuralı (KTR Aşama-3 dinamik menzil pencereleri)
struct TargetRule {
    float min_range_m = 0.0f;
    float max_range_m = 15.0f;
    int priority = 99;  // küçük değer = önce vurulur
};

// Görüntü katmanından (YOLO+takip+IFF) pipeline'a gelen hedef özeti.
// Şimdilik simülasyon/test üretir; C++ görü katmanı hazır olunca o dolduracak.
struct TargetSnapshot {
    int id = -1;
    TargetClass cls = TargetClass::Unknown;
    Affiliation aff = Affiliation::Unknown;
    float distance_m = 0.0f;
    float aim_x_px = 0.0f;  // nişan noktası (balon merkezi), görüntü koordinatı
    float aim_y_px = 0.0f;
    float vx_px_s = 0.0f;  // takipçiden hedef hızı (önleme için)
    float vy_px_s = 0.0f;
    bool visible = true;  // false = coasting (kör uçuş tahmini)
};

// Çift katmanlı geofence: hareket alanı + (fire_margin_deg kadar dar) atış alanı
struct GeofenceCfg {
    float pan_min_deg = -90.0f;
    float pan_max_deg = 90.0f;
    float tilt_min_deg = -10.0f;
    float tilt_max_deg = 45.0f;
    float fire_margin_deg = 5.0f;

    float clampPan(float p) const {
        return p < pan_min_deg ? pan_min_deg : (p > pan_max_deg ? pan_max_deg : p);
    }
    float clampTilt(float t) const {
        return t < tilt_min_deg ? tilt_min_deg : (t > tilt_max_deg ? tilt_max_deg : t);
    }
    bool insideFire(float pan, float tilt) const {
        return pan >= pan_min_deg + fire_margin_deg && pan <= pan_max_deg - fire_margin_deg &&
               tilt >= tilt_min_deg + fire_margin_deg && tilt <= tilt_max_deg - fire_margin_deg;
    }
};

// Tetik disiplini parametreleri (KTR: 15px / 150ms / 500ms / 1000ms)
struct TriggerCfg {
    float aim_tolerance_px = 15.0f;
    uint32_t lock_ms = 150;
    uint32_t burst_ms = 500;
    uint32_t cooldown_ms = 1000;
};

struct PipelineCfg {
    int image_width = 640;
    int image_height = 480;
    float h_fov_deg = 60.0f;
    float v_fov_deg = 45.0f;
    float focal_length_px = 600.0f;
    uint32_t frame_watchdog_ms = 500;  // kare gelmezse SafeLock (KTR)

    GeofenceCfg geofence;
    TriggerCfg trigger;
    BallisticsConfig ballistics;
    std::map<TargetClass, TargetRule> rules;

    // KTR Aşama-3 varsayılanları ile dolu konfigürasyon
    static PipelineCfg defaults();

    float pxToDegX(float px) const { return px * h_fov_deg / (float)image_width; }
    float pxToDegY(float px) const { return px * v_fov_deg / (float)image_height; }
};

}  // namespace sancak
