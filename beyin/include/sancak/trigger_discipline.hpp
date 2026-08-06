#pragma once

#include <cstdint>

#include "sancak/combat_types.hpp"

namespace sancak {

// Tetik disiplini — "sönümleme (settling)" kapısı.
//
// KTR kuralı: nişan sapması aim_tolerance_px altına inecek VE bu hassasiyet
// kesintisiz lock_ms boyunca korunacak; ancak o zaman ateş onayı verilir.
// Amaç: taret sarsıntısı sönmeden (titrerken) tetiğe basılmasını engellemek.
//
// FPS'ten bağımsızdır: kare sayısı değil milisaniye sayar.
class TriggerDiscipline {
public:
    explicit TriggerDiscipline(const TriggerCfg& cfg) : cfg_(cfg) {}

    // Engaging sırasında her güncellemede çağrılır.
    // true = sönümleme tamamlandı, ateş onayı verilebilir.
    bool settled(float aim_error_px, uint32_t now_ms) {
        if (aim_error_px > cfg_.aim_tolerance_px) {
            in_tolerance_ = false;  // sapma büyüdü: sayaç sıfırdan başlar
            return false;
        }
        if (!in_tolerance_) {
            in_tolerance_ = true;
            tolerance_start_ms_ = now_ms;
        }
        return (now_ms - tolerance_start_ms_) >= cfg_.lock_ms;
    }

    // Hedef değişti / duruma girildi: sayaç temizlenir.
    void reset() { in_tolerance_ = false; }

private:
    TriggerCfg cfg_;
    bool in_tolerance_ = false;
    uint32_t tolerance_start_ms_ = 0;
};

}  // namespace sancak
