#pragma once

#include <Arduino.h>

#include "protocol/StatusBits.h"

#include "config.h"

// Emniyet katmanı — "Aptal Aktüatör Prensibi":
//  - E-Stop: donanım kesmesi, kalıcı kilit (reset gerekir)
//  - Limit switch: ilgili yönde hareketi durdur
//  - Haberleşme bekçisi: COMMS_TIMEOUT_MS boyunca paket yoksa tetik kilidi + pozisyon tut
// Bu katman beyinden BAĞIMSIZ çalışır; hiçbir komut bu kilitleri açamaz (E-Stop için reset).
class Safety {
public:
    void begin() {
        pinMode(PIN_ESTOP, INPUT_PULLUP);
        pinMode(PIN_LIMIT_PAN_MIN, INPUT_PULLUP);
        pinMode(PIN_LIMIT_PAN_MAX, INPUT_PULLUP);
        pinMode(PIN_LIMIT_TILT_MIN, INPUT_PULLUP);
        pinMode(PIN_LIMIT_TILT_MAX, INPUT_PULLUP);
        attachInterrupt(digitalPinToInterrupt(PIN_ESTOP), estopIsr, FALLING);
    }

    // Beyinden geçerli (CRC'si doğru) paket her geldiğinde çağrılır.
    void notePacket(uint32_t now_ms) { last_packet_ms_ = now_ms; }

    // SafeLock komutu (beyin isteğiyle kilit; E-Stop'tan farklı olarak açılabilir).
    void setSoftLock(bool on) { soft_lock_ = on; }

    void update(uint32_t now_ms) {
        comms_lost_ = (now_ms - last_packet_ms_) > COMMS_TIMEOUT_MS;
    }

    bool estopActive() const { return estop_flag_; }
    bool commsLost() const { return comms_lost_; }
    bool softLocked() const { return soft_lock_; }

    // Tetik çekilebilir mi? (tüm emniyet şartlarının kesişimi)
    bool fireAllowed() const {
        return !estop_flag_ && !comms_lost_ && !soft_lock_;
    }

    // Hareket serbest mi?
    bool motionAllowed() const { return !estop_flag_ && !soft_lock_; }

    bool limitPanMin() const { return digitalRead(PIN_LIMIT_PAN_MIN) == LOW; }
    bool limitPanMax() const { return digitalRead(PIN_LIMIT_PAN_MAX) == LOW; }
    bool limitTiltMin() const { return digitalRead(PIN_LIMIT_TILT_MIN) == LOW; }
    bool limitTiltMax() const { return digitalRead(PIN_LIMIT_TILT_MAX) == LOW; }

    uint16_t errorCode() const {
        uint16_t e = 0;
        if (estop_flag_) e |= statusbits::kEstop;
        if (comms_lost_) e |= statusbits::kCommsLost;
        if (soft_lock_) e |= statusbits::kSoftLock;
        if (limitPanMin() || limitPanMax()) e |= statusbits::kLimitPan;
        if (limitTiltMin() || limitTiltMax()) e |= statusbits::kLimitTilt;
        return e;
    }

private:
    static void estopIsr() { estop_flag_ = true; }

    static volatile bool estop_flag_;
    uint32_t last_packet_ms_ = 0;
    bool comms_lost_ = true;  // açılışta paket gelene kadar "kayıp" say
    bool soft_lock_ = false;
};
