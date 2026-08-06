#include "sancak/combat_state_machine.hpp"

#include <cmath>

namespace sancak {

const char* toString(CombatState s) {
    switch (s) {
        case CombatState::Idle: return "IDLE";
        case CombatState::Searching: return "SEARCHING";
        case CombatState::Tracking: return "TRACKING";
        case CombatState::Engaging: return "ENGAGING";
        case CombatState::Firing: return "FIRING";
        case CombatState::Cooldown: return "COOLDOWN";
        case CombatState::SafeLock: return "SAFELOCK";
    }
    return "?";
}

PipelineCfg PipelineCfg::defaults() {
    PipelineCfg c;
    // KTR Aşama-3 dinamik angajman pencereleri + tehdit önceliği
    c.rules[TargetClass::BallisticMissile] = {5.0f, 15.0f, 0};
    c.rules[TargetClass::F16] = {10.0f, 15.0f, 1};
    c.rules[TargetClass::Drone] = {0.0f, 15.0f, 2};
    c.rules[TargetClass::Helicopter] = {5.0f, 15.0f, 3};
    return c;
}

const TargetSnapshot* CombatStateMachine::selectTarget(
    const std::vector<TargetSnapshot>& targets) const {
    const TargetSnapshot* best = nullptr;
    int best_priority = 1 << 30;
    float best_distance = 1e9f;
    for (const auto& t : targets) {
        if (t.aff == Affiliation::Friend) continue;  // dost ASLA seçilmez
        auto it = cfg_.rules.find(t.cls);
        const int prio = (it != cfg_.rules.end()) ? it->second.priority : 98;
        if (prio < best_priority ||
            (prio == best_priority && t.distance_m < best_distance)) {
            best = &t;
            best_priority = prio;
            best_distance = t.distance_m;
        }
    }
    return best;
}

bool CombatStateMachine::inEngageRange(const TargetSnapshot& t) const {
    auto it = cfg_.rules.find(t.cls);
    if (it == cfg_.rules.end()) return false;  // kuralı olmayan sınıfa angajman yok
    return t.distance_m >= it->second.min_range_m && t.distance_m <= it->second.max_range_m;
}

float CombatStateMachine::aimErrorPx(const TargetSnapshot& t) const {
    const float dx = t.aim_x_px - (float)cfg_.image_width * 0.5f;
    const float dy = t.aim_y_px - (float)cfg_.image_height * 0.5f;
    return std::sqrt(dx * dx + dy * dy);
}

void CombatStateMachine::enter(CombatState s, uint32_t now_ms) {
    state_ = s;
    state_enter_ms_ = now_ms;
    if (s != CombatState::Engaging) discipline_.reset();
}

CombatStateMachine::Decision CombatStateMachine::update(
    uint32_t now_ms, bool autonomous, bool safety_lock,
    const std::vector<TargetSnapshot>& targets) {
    Decision d;

    // SafeLock her şeyi ezer ve KALICIDIR (Phantom Movement önlemi:
    // kilit açılınca eski hedefe savrulmasın diye locked_id da temizlenir).
    if (safety_lock || state_ == CombatState::SafeLock) {
        if (state_ != CombatState::SafeLock) enter(CombatState::SafeLock, now_ms);
        locked_id_ = -1;
        d.state = state_;
        return d;
    }

    if (!autonomous) {
        if (state_ != CombatState::Idle) enter(CombatState::Idle, now_ms);
        d.state = state_;
        return d;
    }

    const TargetSnapshot* sel = selectTarget(targets);

    switch (state_) {
        case CombatState::Idle:
            enter(CombatState::Searching, now_ms);
            break;

        case CombatState::Searching:
            if (sel) {
                locked_id_ = sel->id;
                enter(CombatState::Tracking, now_ms);
            }
            break;

        case CombatState::Tracking:
            if (!sel) {
                locked_id_ = -1;
                enter(CombatState::Searching, now_ms);
                break;
            }
            locked_id_ = sel->id;
            // Angajman şartı: kesin DÜŞMAN + sınıf menzil penceresinde + görünür
            // (coasting/kör uçuş tahminine ateş edilmez)
            if (sel->aff == Affiliation::Foe && inEngageRange(*sel) && sel->visible) {
                enter(CombatState::Engaging, now_ms);
                // Sönümleme sayacı angajman ANINDA başlar (bir sonraki karede değil):
                discipline_.reset();
                discipline_.settled(aimErrorPx(*sel), now_ms);
            }
            break;

        case CombatState::Engaging: {
            if (!sel || sel->id != locked_id_ || sel->aff != Affiliation::Foe ||
                !inEngageRange(*sel) || !sel->visible) {
                // Hedef kaçtı/değişti/menzil dışı: disiplini sıfırla, geri dön
                enter(sel ? CombatState::Tracking : CombatState::Searching, now_ms);
                if (!sel) locked_id_ = -1;
                break;
            }
            const float err = aimErrorPx(*sel);
            d.aim_error_px = err;
            if (discipline_.settled(err, now_ms)) {
                enter(CombatState::Firing, now_ms);
                d.fire = true;
            }
            break;
        }

        case CombatState::Firing:
            d.fire = true;
            if (now_ms - state_enter_ms_ >= cfg_.trigger.burst_ms) {
                enter(CombatState::Cooldown, now_ms);
                d.fire = false;
            }
            break;

        case CombatState::Cooldown:
            if (now_ms - state_enter_ms_ >= cfg_.trigger.cooldown_ms) {
                // İmha değerlendirmesi: hedef hâlâ listedeyse TAKİP'e dön,
                // kaybolduysa (imha edildi) yeni hedef için ARAMA'ya dön
                const bool still_there =
                    sel != nullptr && sel->id == locked_id_;
                if (!still_there) locked_id_ = -1;
                enter(still_there ? CombatState::Tracking : CombatState::Searching, now_ms);
            }
            break;

        case CombatState::SafeLock:
            break;  // yukarıda ele alındı
    }

    d.state = state_;
    d.target_id = locked_id_;
    return d;
}

void CombatStateMachine::clearSafeLock() {
    if (state_ == CombatState::SafeLock) {
        // Temiz başlangıç: eski hedef/kilit bilgisi taşınmaz
        locked_id_ = -1;
        discipline_.reset();
        state_ = CombatState::Idle;
    }
}

}  // namespace sancak
