#pragma once

// ============================================================================
// SANCAK Gömülü — Donanım konfigürasyonu (tüm pinler ve limitler TEK yerde)
// KTR nihai tasarım: 2x NEMA 34 kapalı çevrim step + endüstriyel sürücü
// (Pulse/Dir), servo tetik, 4x limit switch, E-Stop.
// ============================================================================

// --- Step motor sürücü pinleri (Pulse/Dir) ---
// TODO(saha): Gerçek kablolamaya göre doğrula.
constexpr uint8_t PIN_PAN_PULSE = 8;
constexpr uint8_t PIN_PAN_DIR = 9;
constexpr uint8_t PIN_TILT_PULSE = 10;
constexpr uint8_t PIN_TILT_DIR = 11;
constexpr uint8_t PIN_PAN_ENABLE = 22;   // sürücü enable (LOW aktif olabilir, sürücüye bak)
constexpr uint8_t PIN_TILT_ENABLE = 23;

// --- Limit switch pinleri (INPUT_PULLUP, basılınca LOW) ---
constexpr uint8_t PIN_LIMIT_PAN_MIN = 24;
constexpr uint8_t PIN_LIMIT_PAN_MAX = 25;
constexpr uint8_t PIN_LIMIT_TILT_MIN = 26;
constexpr uint8_t PIN_LIMIT_TILT_MAX = 27;

// --- Emniyet ---
constexpr uint8_t PIN_ESTOP = 2;   // donanım kesmesi (INT4/INT5 pinleri: 2,3,18,19,20,21)
constexpr uint8_t PIN_TRIGGER_SERVO = 12;

// --- Mekanik / sürüş parametreleri ---
// 1.8°/adım, 1/16 mikro adım → 3200 adım/tur. Kayış-kasnak oranını ekle!
// TODO(saha): kasnak oranı ölçülecek (motor kasnağı 24 diş / mil kasnağı 24 diş → 1:1 varsayıldı)
constexpr float STEPS_PER_REV = 3200.0f;
constexpr float GEAR_RATIO_PAN = 1.0f;
constexpr float GEAR_RATIO_TILT = 1.0f;
constexpr float STEPS_PER_DEG_PAN = STEPS_PER_REV * GEAR_RATIO_PAN / 360.0f;
constexpr float STEPS_PER_DEG_TILT = STEPS_PER_REV * GEAR_RATIO_TILT / 360.0f;

// Hız/ivme (adım/s, adım/s²) — TODO(saha): deneme ile ayarlanacak
constexpr float PAN_MAX_SPEED = 8000.0f;
constexpr float PAN_ACCEL = 16000.0f;
constexpr float TILT_MAX_SPEED = 6000.0f;
constexpr float TILT_ACCEL = 12000.0f;

// --- SERT KODLU açı limitleri (KTR: hardcoded limits; geofence'ten BAĞIMSIZ son savunma) ---
constexpr float PAN_MIN_DEG = -90.0f;
constexpr float PAN_MAX_DEG = 90.0f;
constexpr float TILT_MIN_DEG = -10.0f;
constexpr float TILT_MAX_DEG = 45.0f;

// --- Tetik servo ---
constexpr uint8_t TRIGGER_IDLE_ANGLE = 0;    // TODO(saha): mekanik montaja göre
constexpr uint8_t TRIGGER_FIRE_ANGLE = 60;   // TODO(saha)
// Donanımsal emniyet: beyin ne derse desin tetik bu süreden uzun basılı KALAMAZ.
constexpr uint32_t TRIGGER_MAX_ON_MS = 800;

// --- Haberleşme emniyeti (Aptal Aktüatör Prensibi) ---
// Beyinden bu süre boyunca geçerli paket gelmezse: tetik kilit + pozisyon tut.
constexpr uint32_t COMMS_TIMEOUT_MS = 300;

constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t STATUS_PERIOD_MS = 100;  // beyne durum paketi gönderim periyodu
