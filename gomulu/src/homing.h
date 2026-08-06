#pragma once

#include <Arduino.h>

#include "config.h"
#include "safety.h"
#include "step_control.h"

// Açılış referanslama (homing) rutini — ENGELLEMESIZ durum makinesi.
//
// Neden: Açılışta motorun nerede olduğu bilinmez; tüm açı komutları ancak
// bilinen bir mekanik referansa göre anlam kazanır. Kapalı çevrim sürücü
// adım kaçırmayı önler ama MUTLAK konumu bilemez — onu homing verir.
//
// Sıra: önce TILT (namlu bilinen yüksekliğe gelir, pan dönüşü güvenli olur),
// sonra PAN. Her eksen için 3 faz:
//
//   ApproachFast : MIN switch'e doğru hızlı sabit hızla sür (switch zaten
//                  basılıysa faz atlanır)
//   Backoff      : switch bırakılana + HOMING_BACKOFF_DEG kadar geri çekil
//   ApproachSlow : yavaş hızla tekrar yaklaş → tetiklendiği AN konum
//                  *_HOME_SWITCH_DEG olarak işaretlenir (hassas referans)
//
// Emniyet: eksen başına HOMING_TIMEOUT_MS içinde switch bulunamazsa Failed
// (kablo kopuk / switch arızalı olabilir — kör sürmeye devam ETME).
// E-Stop/SafeLock kontrolü ana döngüde yapılır; abort() ile kesilir.
class HomingController {
public:
    enum class Result : uint8_t { InProgress, Done, Failed };

    void start(uint32_t now) {
        axis_ = Axis::Tilt;
        phase_ = Phase::ApproachFast;
        axis_start_ms_ = now;
        result_ = Result::InProgress;
    }

    void abort(StepControl& steppers) {
        steppers.hardStopPan();
        steppers.hardStopTilt();
        result_ = Result::Failed;
    }

    Result update(uint32_t now, StepControl& steppers, const Safety& safety) {
        if (result_ != Result::InProgress) return result_;

        if (now - axis_start_ms_ > HOMING_TIMEOUT_MS) {
            abort(steppers);  // switch hiç bulunamadı: donanım arızası varsay
            return result_;
        }

        const bool tilt = (axis_ == Axis::Tilt);
        const bool sw_pressed = tilt ? safety.limitTiltMin() : safety.limitPanMin();
        const int8_t dir = tilt ? HOMING_DIR_TILT : HOMING_DIR_PAN;
        const float steps_per_deg = tilt ? STEPS_PER_DEG_TILT : STEPS_PER_DEG_PAN;
        const long backoff_steps = lroundf(HOMING_BACKOFF_DEG * steps_per_deg);

        switch (phase_) {
            case Phase::ApproachFast:
                if (sw_pressed) {
                    backoff_start_ = axisPos(steppers, tilt);
                    phase_ = Phase::Backoff;
                    break;
                }
                runAxis(steppers, tilt, dir * HOMING_SPEED_FAST);
                break;

            case Phase::Backoff:
                runAxis(steppers, tilt, -dir * HOMING_SPEED_SLOW);
                if (!sw_pressed &&
                    labs(axisPos(steppers, tilt) - backoff_start_) >= backoff_steps) {
                    phase_ = Phase::ApproachSlow;
                }
                break;

            case Phase::ApproachSlow:
                if (sw_pressed) {
                    // Referans anı: bu mekanik konum = switch açısı
                    if (tilt) {
                        steppers.hardStopTilt();
                        steppers.markTiltDeg(TILT_HOME_SWITCH_DEG);
                        axis_ = Axis::Pan;  // sıradaki eksen
                        phase_ = Phase::ApproachFast;
                        axis_start_ms_ = now;
                    } else {
                        steppers.hardStopPan();
                        steppers.markPanDeg(PAN_HOME_SWITCH_DEG);
                        result_ = Result::Done;
                    }
                    break;
                }
                runAxis(steppers, tilt, dir * HOMING_SPEED_SLOW);
                break;
        }
        return result_;
    }

    Result result() const { return result_; }

private:
    enum class Axis : uint8_t { Tilt, Pan };
    enum class Phase : uint8_t { ApproachFast, Backoff, ApproachSlow };

    static void runAxis(StepControl& s, bool tilt, float steps_per_sec) {
        if (tilt) {
            s.runConstantTilt(steps_per_sec);
        } else {
            s.runConstantPan(steps_per_sec);
        }
    }

    static long axisPos(StepControl& s, bool tilt) {
        return tilt ? s.tiltSteps() : s.panSteps();
    }

    Axis axis_ = Axis::Tilt;
    Phase phase_ = Phase::ApproachFast;
    Result result_ = Result::Failed;  // start() çağrılmadan güvenli varsayılan
    uint32_t axis_start_ms_ = 0;
    long backoff_start_ = 0;
};
