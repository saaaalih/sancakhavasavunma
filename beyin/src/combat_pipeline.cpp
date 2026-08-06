#include "sancak/combat_pipeline.hpp"

namespace sancak {

CombatPipeline::CombatPipeline(const PipelineCfg& cfg, UartLink& link)
    : cfg_(cfg), link_(link), sm_(cfg) {}

void CombatPipeline::solveAim(const TargetSnapshot& t, float& pan_cmd,
                              float& tilt_cmd) const {
    // 1) Ham piksel sapması (görüntü merkezi = namlu ekseni varsayımı;
    //    sahada manual_offset ile kalibre edilecek — TODO LUT taşıması)
    float dx_px = t.aim_x_px - (float)cfg_.image_width * 0.5f;
    float dy_px = t.aim_y_px - (float)cfg_.image_height * 0.5f;

    // 2) Önleme (lead): hedefin hızı × merminin uçuş süresi kadar öne nişan
    const AimCorrection lead =
        leadOffsetPx(t.vx_px_s, t.vy_px_s, t.distance_m, cfg_.ballistics);
    dx_px += lead.x_px;
    dy_px += lead.y_px;

    // 3) Dikey balistik düzeltmeler (metre → piksel, pinhole):
    //    - yerçekimi düşüşü: mermi düşer → nişan YUKARI (görüntüde -y)
    //    - paralaks: kamera-namlu ofseti, zeroing mesafesine göre işaretli
    const float drop_px = metersToPixels(gravityDropM(t.distance_m, cfg_.ballistics),
                                         t.distance_m, cfg_.focal_length_px);
    const float parallax_px =
        metersToPixels(parallaxOffsetM(t.distance_m, cfg_.ballistics),
                       t.distance_m, cfg_.focal_length_px);
    dy_px -= drop_px;      // yukarı nişan al
    dy_px += parallax_px;  // TODO(saha): işaret montaja göre doğrulanacak

    // 4) Piksel → derece (işaret kuralı: görüntüde y aşağı, tilt yukarı pozitif)
    const float pan_err_deg = cfg_.pxToDegX(dx_px);
    const float tilt_err_deg = -cfg_.pxToDegY(dy_px);

    // 5) Mutlak hedef açı (açık döngü: mevcut = son komutlanan) + geofence kelepçe
    pan_cmd = cfg_.geofence.clampPan(current_pan_deg_ + pan_err_deg);
    tilt_cmd = cfg_.geofence.clampTilt(current_tilt_deg_ + tilt_err_deg);
}

CombatPipeline::StepResult CombatPipeline::step(
    const std::vector<TargetSnapshot>& targets, bool frame_valid, uint32_t now_ms) {
    StepResult r;

    // 1) Mega durumunu güncelle
    link_.poll(now_ms);
    r.mega_ready = link_.megaReady(now_ms);

    // Kapalı döngü: "mevcut açı" Mega'nın bildirdiği GERÇEK açıdan alınır.
    // Mega hazır değilse son komut açısı korunur (yedek).
    if (r.mega_ready) {
        current_pan_deg_ = link_.megaPanDeg();
        current_tilt_deg_ = link_.megaTiltDeg();
    }

    // 2) Kare bekçisi (KTR: kamera kopuk/donuksa 500ms'de SafeLock)
    if (frame_valid) {
        last_valid_frame_ms_ = now_ms;
        had_frame_ = true;
    }
    const bool frame_watchdog_tripped =
        had_frame_ && (now_ms - last_valid_frame_ms_) > cfg_.frame_watchdog_ms;

    // 3) Emniyet toplaması: Mega arıza/E-Stop veya kare bekçisi → SafeLock
    const bool safety_lock =
        frame_watchdog_tripped || link_.estopped() || link_.faulted();

    // 4) Durum makinesi (Mega hazır değilse angajmana girilmez: otonom kapalı say)
    const auto d = sm_.update(now_ms, autonomous_ && r.mega_ready, safety_lock, targets);
    r.state = d.state;
    r.target_id = d.target_id;
    r.aim_error_px = d.aim_error_px;

    // 5) SafeLock: Mega'ya bir kez bildir (kuyruk temiz, tetik kapalı)
    if (d.state == CombatState::SafeLock) {
        if (!safelock_sent_) {
            link_.sendSafeLock(true, now_ms);
            link_.sendTrigger(false, now_ms);
            last_fire_sent_ = false;
            safelock_sent_ = true;
        }
        link_.tick(now_ms);
        return r;
    }

    // 6) Nişan: kilitli hedef varsa çöz ve gönder
    if (d.target_id >= 0) {
        const TargetSnapshot* sel = nullptr;
        for (const auto& t : targets) {
            if (t.id == d.target_id) {
                sel = &t;
                break;
            }
        }
        if (sel) {
            float pan_cmd = 0.0f, tilt_cmd = 0.0f;
            solveAim(*sel, pan_cmd, tilt_cmd);
            link_.sendAim(pan_cmd, tilt_cmd, sel->distance_m, now_ms);
            // Mega hazır DEĞİLSE komut açısını yedek olarak sakla (açık döngü
            // geri dönüşü); hazırsa gerçek açı bir sonraki poll'da güncellenir.
            if (!r.mega_ready) {
                current_pan_deg_ = pan_cmd;
                current_tilt_deg_ = tilt_cmd;
            }
            last_cmd_pan_deg_ = pan_cmd;
            last_cmd_tilt_deg_ = tilt_cmd;
            r.aim_sent = true;
            r.pan_cmd_deg = pan_cmd;
            r.tilt_cmd_deg = tilt_cmd;
        }
    }

    // 7) Tetik: durum makinesi ateş diyor + namlunun GERÇEK açısı ATIŞ alanında
    // (kapalı döngü: taretin komut edildiği değil, ulaştığı konum baz alınır)
    const bool fire =
        d.fire && cfg_.geofence.insideFire(current_pan_deg_, current_tilt_deg_);
    if (fire != last_fire_sent_) {
        link_.sendTrigger(fire, now_ms);
        last_fire_sent_ = fire;
    }
    r.fire = fire;

    // 8) Keepalive garantisi (Mega'nın 300ms bekçisi)
    link_.tick(now_ms);
    return r;
}

void CombatPipeline::clearSafeLock(uint32_t now_ms) {
    sm_.clearSafeLock();
    safelock_sent_ = false;
    link_.sendSafeLock(false, now_ms);
    // Bekçiyi yeniden kurmak için taze kare bekle
    had_frame_ = false;
}

}  // namespace sancak
