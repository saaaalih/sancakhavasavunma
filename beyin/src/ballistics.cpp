#include "sancak/ballistics.hpp"

#include <algorithm>

namespace sancak {

float timeOfFlight(float distance_m, float muzzle_velocity_mps) {
    if (muzzle_velocity_mps <= 0.0f) return 0.0f;
    return distance_m / muzzle_velocity_mps;
}

float gravityDropM(float distance_m, const BallisticsConfig& cfg) {
    const float t = timeOfFlight(distance_m, cfg.muzzle_velocity_mps);
    return 0.5f * cfg.gravity * t * t;
}

float parallaxOffsetM(float distance_m, const BallisticsConfig& cfg) {
    if (distance_m <= 0.0f) return 0.0f;
    // Zeroing mesafesinde sıfır; yakında pozitif, uzakta negatif sapma.
    return cfg.camera_barrel_offset_y_m * (1.0f - distance_m / cfg.zeroing_distance_m);
}

AimCorrection leadOffsetPx(float target_vx_px, float target_vy_px,
                           float distance_m, const BallisticsConfig& cfg) {
    const float t = timeOfFlight(distance_m, cfg.muzzle_velocity_mps);
    return {target_vx_px * t, target_vy_px * t};
}

float metersToPixels(float meters, float distance_m, float focal_length_px) {
    if (distance_m <= 0.0f) return 0.0f;
    return meters * focal_length_px / distance_m;
}

}  // namespace sancak
