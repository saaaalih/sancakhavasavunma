#pragma once

#include <Arduino.h>
#include <AccelStepper.h>

#include "config.h"

// Pan/Tilt step motor kontrolü (Pulse/Dir, ivme rampalı = kinematik yumuşatma).
// Açı komutları derece cinsinden gelir; sert kodlu limitlerle kelepçelenir.
class StepControl {
public:
    StepControl()
        : pan_(AccelStepper::DRIVER, PIN_PAN_PULSE, PIN_PAN_DIR),
          tilt_(AccelStepper::DRIVER, PIN_TILT_PULSE, PIN_TILT_DIR) {}

    void begin() {
        pinMode(PIN_PAN_ENABLE, OUTPUT);
        pinMode(PIN_TILT_ENABLE, OUTPUT);
        enable(false);
        pan_.setMaxSpeed(PAN_MAX_SPEED);
        pan_.setAcceleration(PAN_ACCEL);
        tilt_.setMaxSpeed(TILT_MAX_SPEED);
        tilt_.setAcceleration(TILT_ACCEL);
        // Açılış pozisyonu = 0° kabul edilir (homing yapılana kadar).
        // TODO: limit switch'lere sürerek homing rutini eklenecek.
    }

    void enable(bool on) {
        // TODO(saha): sürücünün enable polaritesini doğrula (LOW-aktif yaygın)
        digitalWrite(PIN_PAN_ENABLE, on ? LOW : HIGH);
        digitalWrite(PIN_TILT_ENABLE, on ? LOW : HIGH);
        enabled_ = on;
    }

    // Hedef açı komutu (derece). Sert limitlerle kelepçelenir.
    void moveToDeg(float pan_deg, float tilt_deg) {
        pan_deg = constrain(pan_deg, PAN_MIN_DEG, PAN_MAX_DEG);
        tilt_deg = constrain(tilt_deg, TILT_MIN_DEG, TILT_MAX_DEG);
        pan_.moveTo(lroundf(pan_deg * STEPS_PER_DEG_PAN));
        tilt_.moveTo(lroundf(tilt_deg * STEPS_PER_DEG_TILT));
    }

    // Olduğu yerde dur (SafeLock: hold position, rampalı yavaşlama).
    void holdPosition() {
        pan_.stop();
        tilt_.stop();
    }

    // Ana döngüden mümkün olduğunca sık çağrılmalı (pulse üretimi).
    void run() {
        pan_.run();
        tilt_.run();
    }

    float panDeg() const { return (float)pan_.currentPosition() / STEPS_PER_DEG_PAN; }
    float tiltDeg() const { return (float)tilt_.currentPosition() / STEPS_PER_DEG_TILT; }
    bool isEnabled() const { return enabled_; }

private:
    // AccelStepper const-correct değil; pozisyon okumak için mutable.
    mutable AccelStepper pan_;
    mutable AccelStepper tilt_;
    bool enabled_ = false;
};
