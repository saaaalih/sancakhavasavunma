#pragma once

#include <cstdint>
#include <memory>

#include "protocol/FrameParser.h"
#include "protocol/StatusBits.h"

#include "sancak/serial_transport.hpp"

namespace sancak {

// Mega (aktüatör) bağlantı yöneticisi.
//
// Sorumluluklar:
//  - Aim / Trigger / SafeLock çerçevelerini gönderir (ortak FrameParser::buildFrame)
//  - Mega'nın Status paketlerini dinler → hazır/homing/fault durumunu takip eder
//  - KEEPALIVE: Mega'nın 300ms haberleşme bekçisini (Aptal Aktüatör) doyurmak için
//    en geç kKeepaliveMs arayla bir şey gönderir (son Aim; hiç Aim yoksa Trigger(false))
//
// Kullanım (pipeline döngüsünden):
//    link.poll(now);                    // gelen Status'ları işle
//    if (link.megaReady(now)) link.sendAim(pan, tilt, dist, now);
//    link.tick(now);                    // keepalive garantisi
//
// Zaman, test edilebilirlik için dışarıdan milisaniye olarak verilir
// (üretimde steady_clock, testte sahte saat).
class UartLink {
public:
    static constexpr uint32_t kKeepaliveMs = 100;      // < Mega COMMS_TIMEOUT_MS (300)
    static constexpr uint32_t kStatusTimeoutMs = 500;  // Status kesilirse bağlantı kopuk say

    explicit UartLink(std::unique_ptr<ITransport> transport);

    // --- Gönderim ---
    void sendAim(float pan_deg, float tilt_deg, float distance_m, uint32_t now_ms);
    void sendTrigger(bool fire, uint32_t now_ms);
    void sendSafeLock(bool enable, uint32_t now_ms);

    // --- Döngü ---
    void poll(uint32_t now_ms);  // rx baytlarını oku, Status çerçevelerini işle
    void tick(uint32_t now_ms);  // keepalive: gerekiyorsa son durumu tekrar gönder

    // --- Mega durumu ---
    bool transportOpen() const;
    // Son kStatusTimeoutMs içinde Status alındı mı?
    bool connected(uint32_t now_ms) const;
    // Bağlı + Mega READY (homing bitti, arıza yok, emniyet açık)?
    bool megaReady(uint32_t now_ms) const;
    bool homingActive() const { return (error_code_ & statusbits::kHomingActive) != 0; }
    bool faulted() const { return (error_code_ & statusbits::kFault) != 0; }
    bool estopped() const { return (error_code_ & statusbits::kEstop) != 0; }
    uint16_t errorCode() const { return error_code_; }
    uint32_t statusCount() const { return status_count_; }
    // v2: Mega'nın bildirdiği gerçek taret açısı (kapalı döngü nişan).
    // Yalnızca megaReady() iken anlamlıdır (homing öncesi referanssız).
    float megaPanDeg() const { return mega_pan_deg_; }
    float megaTiltDeg() const { return mega_tilt_deg_; }

private:
    void sendFrame(uint8_t type, const void* payload, uint8_t len, uint32_t now_ms);
    void handleFrame(const FrameParser::Frame& f, uint32_t now_ms);

    std::unique_ptr<ITransport> transport_;
    FrameParser parser_;

    // tx durumu (keepalive için)
    uint32_t last_tx_ms_ = 0;
    bool have_aim_ = false;
    AimPayload last_aim_{};
    bool last_fire_ = false;

    // rx durumu (Mega'dan gelen son Status)
    bool have_status_ = false;
    uint32_t last_status_ms_ = 0;
    uint8_t system_ok_ = 0;
    uint16_t error_code_ = 0;
    uint32_t status_count_ = 0;
    float mega_pan_deg_ = 0.0f;
    float mega_tilt_deg_ = 0.0f;
};

}  // namespace sancak
