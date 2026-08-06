#pragma once

// Balistik çözücü — SAF fonksiyonlar (donanımsız birim test edilebilir).
// Referans: referans/arkadas_repo/raspi/src/sancak/ballistics_manager.cpp
// (oradaki mantık gözden geçirilerek buraya taşınacak).

namespace sancak {

struct BallisticsConfig {
    float muzzle_velocity_mps = 90.0f;
    float camera_barrel_offset_y_m = 0.05f;  // kamera-namlu dikey ofset (KTR: 5cm)
    float zeroing_distance_m = 10.0f;
    float gravity = 9.81f;
};

struct AimCorrection {
    float x_px = 0.0f;
    float y_px = 0.0f;
};

// Merminin hedefe uçuş süresi (basit model; sürtünme yok).
float timeOfFlight(float distance_m, float muzzle_velocity_mps);

// Yerçekimi düşüşü telafisi: 0.5 * g * t^2 → metre cinsinden dikey düzeltme.
float gravityDropM(float distance_m, const BallisticsConfig& cfg);

// Paralaks düzeltmesi (metre): kamera-namlu ofseti, zeroing mesafesine göre.
float parallaxOffsetM(float distance_m, const BallisticsConfig& cfg);

// Hareketli hedef için önleme (lead): hedef hızı (px/s) * uçuş süresi → px kayma.
AimCorrection leadOffsetPx(float target_vx_px, float target_vy_px,
                           float distance_m, const BallisticsConfig& cfg);

// Metre → piksel dönüşümü (pinhole: focal_px / distance).
float metersToPixels(float meters, float distance_m, float focal_length_px);

// TODO: Doğrusal LUT interpolasyonu (saha kalibrasyon tablosu) buraya taşınacak.

}  // namespace sancak
