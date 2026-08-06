/*
 * SANCAK Gömülü Sistem — Arduino Mega 2560 (Aktüatör Katmanı)
 *
 * Görev: Beyinden (Raspberry Pi 5) USB-seri üzerinden gelen CRC16'lı ikili
 * çerçeveleri (ortak/protocol) uygulamak: step motorları sürmek (Pulse/Dir),
 * tetik servosunu kontrol etmek ve tüm emniyet kilitlerini işletmek.
 *
 * Mimari ilkeler (KTR):
 *  - Aptal Aktüatör: ateş inisiyatifi asla burada alınmaz; veri akışı kesilirse
 *    tetik kilitlenir (Safety::commsLost).
 *  - Sert kodlu açı limitleri (StepControl::moveToDeg içinde kelepçe).
 *  - E-Stop donanım kesmesi; kalıcı kilit, reset gerekir.
 *  - Kinematik yumuşatma: AccelStepper ivme rampası (kırbaç etkisi önlenir).
 */

#include <Arduino.h>

#include "protocol/FrameParser.h"

#include "config.h"
#include "safety.h"
#include "step_control.h"
#include "trigger.h"

volatile bool Safety::estop_flag_ = false;

namespace {

FrameParser parser;
Safety safety;
StepControl steppers;
TriggerServo trigger;

uint32_t last_status_ms = 0;

void handleFrame(const FrameParser::Frame& f, uint32_t now) {
    safety.notePacket(now);

    switch (f.type) {
        case MsgType::Aim: {
            if (f.len != sizeof(AimPayload)) return;
            AimPayload p;
            memcpy(&p, f.payload, sizeof(p));
            if (safety.motionAllowed()) {
                steppers.moveToDeg(p.pan_deg, p.tilt_deg);
            }
            break;
        }
        case MsgType::Trigger: {
            if (f.len != sizeof(TriggerPayload)) return;
            TriggerPayload p;
            memcpy(&p, f.payload, sizeof(p));
            trigger.set(p.fire != 0, now);
            break;
        }
        case MsgType::SafeLock: {
            if (f.len != sizeof(SafeLockPayload)) return;
            SafeLockPayload p;
            memcpy(&p, f.payload, sizeof(p));
            safety.setSoftLock(p.enable != 0);
            if (p.enable) {
                steppers.holdPosition();
                trigger.set(false, now);
            }
            break;
        }
        default:
            break;  // bilinmeyen tip: yoksay
    }
}

void sendStatus(uint32_t now) {
    if (now - last_status_ms < STATUS_PERIOD_MS) return;
    last_status_ms = now;

    StatusPayload s;
    s.system_ok = safety.fireAllowed() ? 1 : 0;
    s.error_code = safety.errorCode();

    uint8_t buf[sizeof(StatusPayload) + 6];
    const size_t n = FrameParser::buildFrame(
        buf, sizeof(buf), MsgType::Status,
        reinterpret_cast<const uint8_t*>(&s), sizeof(s));
    Serial.write(buf, n);
}

}  // namespace

void setup() {
    Serial.begin(SERIAL_BAUD);
    safety.begin();
    steppers.begin();
    trigger.begin();
    steppers.enable(true);
}

void loop() {
    const uint32_t now = millis();

    // 1. Seri alım → çerçeve ayrıştır
    while (Serial.available() > 0) {
        if (parser.feed((uint8_t)Serial.read(), now)) {
            handleFrame(parser.frame(), now);
            parser.consume();
        }
    }

    // 2. Emniyet güncelle (haberleşme bekçisi dahil)
    safety.update(now);

    // 3. E-Stop / kilit durumunda hareketi durdur
    if (!safety.motionAllowed()) {
        steppers.holdPosition();
    }
    if (safety.commsLost()) {
        // Aptal Aktüatör: veri akışı yoksa tetik düşer, taret olduğu yerde tutulur
        steppers.holdPosition();
    }

    // 4. Tetik (emniyet süzgecinden geçerek)
    trigger.update(now, safety.fireAllowed());

    // 5. Step pulse üretimi (mümkün olduğunca sık)
    steppers.run();

    // 6. Periyodik durum telemetrisi
    sendStatus(now);
}
