#pragma once

#include <cstdint>
#include <vector>

#include "sancak/combat_state_machine.hpp"
#include "sancak/combat_types.hpp"
#include "sancak/uart_link.hpp"

namespace sancak {

// Combat Pipeline — beyin orkestrasyonu.
//
// Görüntü katmanından hedef listesi alır (kamera/YOLO/takip C++'a taşınana
// kadar simülasyon veya Python köprüsü besler), şunları yapar:
//   1. UartLink poll (Mega durumu) + kare bekçisi (500ms kare yoksa SafeLock)
//   2. CombatStateMachine güncelle → durum + hedef + ateş kararı
//   3. Seçili hedef için NİŞAN ÇÖZÜMÜ:
//        piksel sapma → derece  (+ önleme (lead), yerçekimi düşüşü, paralaks)
//   4. Geofence kelepçe (hareket) + atış alanı kontrolü (fire inhibit)
//   5. UartLink'e Aim/Trigger gönder + keepalive tick
//
// Açık döngü not: Mega'dan açı geri beslemesi henüz yok (StatusPayload'da
// pozisyon alanı yok — protokol genişletmesi TODO). Bu yüzden "mevcut açı" =
// son komutlanan açı varsayılır; Mega'nın rampası hedefe zamanla ulaşır.
class CombatPipeline {
public:
    struct StepResult {
        CombatState state = CombatState::Idle;
        int target_id = -1;
        bool fire = false;
        bool aim_sent = false;
        float pan_cmd_deg = 0.0f;
        float tilt_cmd_deg = 0.0f;
        float aim_error_px = 0.0f;
        bool mega_ready = false;
    };

    CombatPipeline(const PipelineCfg& cfg, UartLink& link);

    // Ana adım — görüntü katmanı her karede çağırır.
    // frame_valid=false: kare alınamadı (bekçi süresi işler).
    StepResult step(const std::vector<TargetSnapshot>& targets, bool frame_valid,
                    uint32_t now_ms);

    void setAutonomous(bool on) { autonomous_ = on; }
    bool autonomous() const { return autonomous_; }
    void clearSafeLock(uint32_t now_ms);

    float currentPanDeg() const { return current_pan_deg_; }
    float currentTiltDeg() const { return current_tilt_deg_; }

private:
    // Balistik düzeltmeli nişan: hedefin piksel sapmasını pan/tilt hedef
    // açılarına çevirir (işaret kuralları combat_types.hpp başlığında).
    void solveAim(const TargetSnapshot& t, float& pan_cmd, float& tilt_cmd) const;

    PipelineCfg cfg_;
    UartLink& link_;
    CombatStateMachine sm_;

    bool autonomous_ = false;
    uint32_t last_valid_frame_ms_ = 0;
    bool had_frame_ = false;
    bool safelock_sent_ = false;
    bool last_fire_sent_ = false;

    float current_pan_deg_ = 0.0f;   // son komutlanan açı (açık döngü)
    float current_tilt_deg_ = 0.0f;
};

}  // namespace sancak
