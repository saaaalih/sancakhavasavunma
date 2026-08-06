#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "sancak/ballistics.hpp"

using namespace sancak;
using Catch::Matchers::WithinAbs;

TEST_CASE("Ucus suresi: mesafe / namlu hizi") {
    CHECK_THAT(timeOfFlight(90.0f, 90.0f), WithinAbs(1.0f, 1e-5f));
    CHECK_THAT(timeOfFlight(0.0f, 90.0f), WithinAbs(0.0f, 1e-5f));
    CHECK_THAT(timeOfFlight(10.0f, 0.0f), WithinAbs(0.0f, 1e-5f));  // bölme koruması
}

TEST_CASE("Yercekimi dususu: 0.5*g*t^2") {
    BallisticsConfig cfg;
    cfg.muzzle_velocity_mps = 90.0f;
    // 15m → t = 1/6 s → 0.5*9.81*(1/6)^2 ≈ 0.13625 m
    CHECK_THAT(gravityDropM(15.0f, cfg), WithinAbs(0.13625f, 1e-3f));
    // Mesafe arttıkça düşüş artmalı
    CHECK(gravityDropM(15.0f, cfg) > gravityDropM(5.0f, cfg));
}

TEST_CASE("Paralaks: zeroing mesafesinde sifir") {
    BallisticsConfig cfg;
    cfg.zeroing_distance_m = 10.0f;
    cfg.camera_barrel_offset_y_m = 0.05f;
    CHECK_THAT(parallaxOffsetM(10.0f, cfg), WithinAbs(0.0f, 1e-6f));
    CHECK(parallaxOffsetM(5.0f, cfg) > 0.0f);   // yakında pozitif
    CHECK(parallaxOffsetM(15.0f, cfg) < 0.0f);  // uzakta negatif
}

TEST_CASE("Onleme (lead): hiz * ucus suresi") {
    BallisticsConfig cfg;
    cfg.muzzle_velocity_mps = 90.0f;
    const auto lead = leadOffsetPx(180.0f, -90.0f, 90.0f, cfg);  // t = 1s
    CHECK_THAT(lead.x_px, WithinAbs(180.0f, 1e-3f));
    CHECK_THAT(lead.y_px, WithinAbs(-90.0f, 1e-3f));
}

TEST_CASE("Metre-piksel donusumu (pinhole)") {
    // 0.12m balon, 600px focal, 6m mesafe → 12px
    CHECK_THAT(metersToPixels(0.12f, 6.0f, 600.0f), WithinAbs(12.0f, 1e-3f));
    CHECK_THAT(metersToPixels(0.12f, 0.0f, 600.0f), WithinAbs(0.0f, 1e-6f));
}
