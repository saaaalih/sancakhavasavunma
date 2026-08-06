#pragma once

#include <cstdint>
#include <vector>

#include "sancak/combat_types.hpp"
#include "sancak/trigger_discipline.hpp"

namespace sancak {

// Savaş Durum Makinesi (KTR Bölüm 4.4.2'nin uygulaması).
//
//   Idle → (otonom açık) → Searching → (hedef seçildi) → Tracking
//     → (düşman + menzilde + görünür) → Engaging
//     → (sönümleme tamam) → Firing (burst_ms) → Cooldown (cooldown_ms)
//     → hedef hâlâ sahadaysa Tracking, yoksa (imha!) Searching
//   Her durumdan → SafeLock (safety_lock girişiyle; KALICI, clearSafeLock ile çıkılır)
//
// Girdi olarak görüntü katmanının ürettiği TargetSnapshot listesi alır;
// IFF kararı (çoğunluk oylaması) görüntü katmanının işidir, burada
// affiliation hazır gelir. Tetik ZAMANLAMASI burada (beyinde) — Mega'da
// yalnızca donanımsal emniyet vardır (2026-08-06 kararı).
class CombatStateMachine {
public:
    struct Decision {
        CombatState state = CombatState::Idle;
        int target_id = -1;
        bool fire = false;
        float aim_error_px = 0.0f;  // seçili hedefin merkezden sapması (telemetri için)
    };

    explicit CombatStateMachine(const PipelineCfg& cfg)
        : cfg_(cfg), discipline_(cfg.trigger) {}

    Decision update(uint32_t now_ms, bool autonomous, bool safety_lock,
                    const std::vector<TargetSnapshot>& targets);

    void clearSafeLock();
    CombatState state() const { return state_; }

private:
    // Öncelik (küçük=önce) → mesafe sırasıyla düşman-olmayan-dost hedef seç.
    // Dostlar asla seçilmez; Unknown izlenir ama Engaging'e geçemez.
    const TargetSnapshot* selectTarget(const std::vector<TargetSnapshot>& targets) const;

    bool inEngageRange(const TargetSnapshot& t) const;
    float aimErrorPx(const TargetSnapshot& t) const;
    void enter(CombatState s, uint32_t now_ms);

    PipelineCfg cfg_;
    TriggerDiscipline discipline_;
    CombatState state_ = CombatState::Idle;
    int locked_id_ = -1;
    uint32_t state_enter_ms_ = 0;
};

}  // namespace sancak
