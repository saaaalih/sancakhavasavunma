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
    long panSteps() const { return pan_.currentPosition(); }
    long tiltSteps() const { return tilt_.currentPosition(); }
    bool isEnabled() const { return enabled_; }

    // --- Homing yardımcıları (rampasız sabit hız; SADECE homing kullanır) ---
    // Not: runSpeed() ivme profilini atlar; normal harekette moveToDeg+run kullanılır.
    void runConstantPan(float steps_per_sec) {
        pan_.setSpeed(steps_per_sec);
        pan_.runSpeed();
    }
    void runConstantTilt(float steps_per_sec) {
        tilt_.setSpeed(steps_per_sec);
        tilt_.runSpeed();
    }
    // Anında dur: hız sıfırlanır, hedef = mevcut konum (AccelStepper semantiği).
    void hardStopPan() { pan_.setCurrentPosition(pan_.currentPosition()); }
    void hardStopTilt() { tilt_.setCurrentPosition(tilt_.currentPosition()); }
    // Mevcut mekanik konumu bilinen açı olarak işaretle (homing referansı).
    void markPanDeg(float deg) { pan_.setCurrentPosition(lroundf(deg * STEPS_PER_DEG_PAN)); }
    void markTiltDeg(float deg) { tilt_.setCurrentPosition(lroundf(deg * STEPS_PER_DEG_TILT)); }

private:
    // AccelStepper const-correct değil; pozisyon okumak için mutable.
    mutable AccelStepper pan_;
    mutable AccelStepper tilt_;
    bool enabled_ = false;
};
