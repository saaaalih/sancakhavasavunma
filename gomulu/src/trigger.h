#pragma once

#include <Arduino.h>
#include <Servo.h>

#include "config.h"

// Tetik servosu.
// KARAR (2026-08-06): burst/cooldown KARAR mantığı beyindedir; burada yalnızca
// donanımsal emniyet vardır: TRIGGER_MAX_ON_MS'ten uzun basılı kalamaz ve
// fire(true) sürekli tazelenmek zorundadır (beyin komutu kesilirse tetik düşer).
// Not: Sınıf adı "Trigger" olamaz — ProtocolDef.h'teki MsgType::Trigger
// enumeratörü (kapsamsız enum) ile çakışır.
class TriggerServo {
public:
    void begin() {
        servo_.attach(PIN_TRIGGER_SERVO);
        release();
    }

    // Beyinden gelen tetik komutu (her Trigger paketi ile çağrılır).
    void set(bool fire, uint32_t now_ms) {
        if (fire && !firing_) {
            fire_start_ms_ = now_ms;
        }
        want_fire_ = fire;
    }

    // fire_allowed: Safety::fireAllowed() sonucu. Her döngüde çağrılır.
    void update(uint32_t now_ms, bool fire_allowed) {
        bool should_fire = want_fire_ && fire_allowed;
        // Donanımsal üst sınır: beyin ne derse desin
        if (should_fire && (now_ms - fire_start_ms_) > TRIGGER_MAX_ON_MS) {
            should_fire = false;
        }
        if (should_fire && !firing_) {
            servo_.write(TRIGGER_FIRE_ANGLE);
            firing_ = true;
        } else if (!should_fire && firing_) {
            release();
        }
    }

    bool isFiring() const { return firing_; }

private:
    void release() {
        servo_.write(TRIGGER_IDLE_ANGLE);
        firing_ = false;
    }

    Servo servo_;
    bool want_fire_ = false;
    bool firing_ = false;
    uint32_t fire_start_ms_ = 0;
};
