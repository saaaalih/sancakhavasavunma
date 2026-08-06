/*
 * SANCAK Gömülü Sistem — Arduino Mega 2560 (Aktüatör Katmanı)
 *
 * Görev: Beyinden (Raspberry Pi 5) USB-seri üzerinden gelen CRC16'lı ikili
 * çerçeveleri (ortak/protocol) uygulamak: step motorları sürmek (Pulse/Dir),
 * tetik servosunu kontrol etmek ve tüm emniyet kilitlerini işletmek.
 *
 * Sistem durumları:
 *   HOMING → açılışta eksenler limit switch'lere referanslanır; Aim/Trigger yok sayılır
 *   READY  → normal çalışma (beyinden komut kabul edilir)
 *   FAULT  → homing başarısız / E-Stop / SafeLock ile kesinti; RESET gerekir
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
#include "homing.h"
#include "safety.h"
#include "step_control.h"
#include "trigger.h"

volatile bool Safety::estop_flag_ = false;

namespace {

enum class SysState : uint8_t { Homing, Ready, Fault };

FrameParser parser;
Safety safety;
StepControl steppers;
TriggerServo trigger;
HomingController homing;

SysState sys_state = SysState::Homing;
uint32_t last_status_ms = 0;

void handleFrame(const FrameParser::Frame& f, uint32_t now) {
    safety.notePacket(now);

    switch (f.type) {
        case MsgType::Aim: {
            if (f.len != sizeof(AimPayload)) return;
            // Homing bitmeden açı komutları anlamsız (referans yok) → yok say
            if (sys_state != SysState::Ready) return;
            AimPayload p;
            memcpy(&p, f.payload, sizeof(p));
            if (safety.motionAllowed()) {
                steppers.moveToDeg(p.pan_deg, p.tilt_deg);
            }
            break;
        }
        case MsgType::Trigger: {
            if (f.len != sizeof(TriggerPayload)) return;
            if (sys_state != SysState::Ready) return;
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
    s.system_ok = (sys_state == SysState::Ready && safety.fireAllowed()) ? 1 : 0;
    s.error_code = safety.errorCode();
    if (sys_state == SysState::Homing) s.error_code |= statusbits::kHomingActive;
    if (sys_state == SysState::Fault) s.error_code |= statusbits::kFault;
    // v2: açı geri beslemesi (homing referanslı; READY öncesi beyin kullanmaz)
    s.pan_deg = steppers.panDeg();
    s.tilt_deg = steppers.tiltDeg();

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
    homing.start(millis());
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

    // 3. Sistem durum makinesi
    switch (sys_state) {
        case SysState::Homing: {
            // E-Stop veya SafeLock homing'i keser → FAULT (yarım referansla
            // devam edilmez; reset ile temiz homing gerekir).
            // NOT: commsLost homing'i ENGELLEMEZ — açılışta beyin henüz bağlı değil.
            if (!safety.motionAllowed()) {
                homing.abort(steppers);
                sys_state = SysState::Fault;
                break;
            }
            const auto r = homing.update(now, steppers, safety);
            if (r == HomingController::Result::Done) {
                steppers.moveToDeg(0.0f, 0.0f);  // park pozisyonuna rampalı git
                sys_state = SysState::Ready;
            } else if (r == HomingController::Result::Failed) {
                steppers.enable(false);  // switch bulunamadı: motorları bırak
                sys_state = SysState::Fault;
            }
            trigger.update(now, false);  // homing sırasında tetik daima kapalı
            break;
        }

        case SysState::Ready:
            if (!safety.motionAllowed()) {
                steppers.holdPosition();
            }
            if (safety.commsLost()) {
                // Aptal Aktüatör: veri akışı yoksa tetik düşer, taret tutulur
                steppers.holdPosition();
            }
            trigger.update(now, safety.fireAllowed());
            steppers.run();  // rampalı pulse üretimi
            break;

        case SysState::Fault:
            trigger.update(now, false);
            // Motorlar: E-Stop'ta hold, homing arızasında disable edilmiş durumda.
            break;
    }

    // 4. Periyodik durum telemetrisi
    sendStatus(now);
}
