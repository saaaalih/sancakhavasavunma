#include "sancak/uart_link.hpp"

#include <cstring>

namespace sancak {

UartLink::UartLink(std::unique_ptr<ITransport> transport)
    : transport_(std::move(transport)) {}

void UartLink::sendFrame(uint8_t type, const void* payload, uint8_t len, uint32_t now_ms) {
    if (!transport_ || !transport_->isOpen()) return;
    uint8_t buf[FrameParser::kMaxPayload + 6];
    const size_t n = FrameParser::buildFrame(
        buf, sizeof(buf), type, static_cast<const uint8_t*>(payload), len);
    if (n == 0) return;
    if (transport_->write(buf, n)) {
        last_tx_ms_ = now_ms;
    }
}

void UartLink::sendAim(float pan_deg, float tilt_deg, float distance_m, uint32_t now_ms) {
    AimPayload p{};
    p.pan_deg = pan_deg;
    p.tilt_deg = tilt_deg;
    p.distance_m = distance_m;
    sendFrame(MsgType::Aim, &p, sizeof(p), now_ms);
    last_aim_ = p;
    have_aim_ = true;
}

void UartLink::sendTrigger(bool fire, uint32_t now_ms) {
    TriggerPayload p{};
    p.fire = fire ? 1u : 0u;
    sendFrame(MsgType::Trigger, &p, sizeof(p), now_ms);
    last_fire_ = fire;
}

void UartLink::sendSafeLock(bool enable, uint32_t now_ms) {
    SafeLockPayload p{};
    p.enable = enable ? 1u : 0u;
    sendFrame(MsgType::SafeLock, &p, sizeof(p), now_ms);
}

void UartLink::tick(uint32_t now_ms) {
    if (!transport_ || !transport_->isOpen()) return;
    if (now_ms - last_tx_ms_ < kKeepaliveMs) return;

    // Mega'nın haberleşme bekçisini doyur: son bilinen durumu tekrarla.
    if (have_aim_) {
        AimPayload p = last_aim_;
        sendFrame(MsgType::Aim, &p, sizeof(p), now_ms);
        if (last_fire_) {
            TriggerPayload t{1};
            sendFrame(MsgType::Trigger, &t, sizeof(t), now_ms);
        }
    } else {
        // Henüz nişan yok (örn. Mega homing'de): zararsız kalp atışı
        TriggerPayload t{0};
        sendFrame(MsgType::Trigger, &t, sizeof(t), now_ms);
    }
}

void UartLink::poll(uint32_t now_ms) {
    if (!transport_ || !transport_->isOpen()) return;
    uint8_t buf[256];
    for (;;) {
        const size_t n = transport_->read(buf, sizeof(buf));
        if (n == 0) break;
        for (size_t i = 0; i < n; ++i) {
            if (parser_.feed(buf[i], now_ms)) {
                handleFrame(parser_.frame(), now_ms);
                parser_.consume();
            }
        }
        if (n < sizeof(buf)) break;  // tampon boşaldı
    }
}

void UartLink::handleFrame(const FrameParser::Frame& f, uint32_t now_ms) {
    switch (f.type) {
        case MsgType::Status: {
            // len kontrolü: v1 (3 bayt) veya bozuk Status sessizce reddedilir
            if (f.len != sizeof(StatusPayload)) return;
            StatusPayload s{};
            std::memcpy(&s, f.payload, sizeof(s));
            system_ok_ = s.system_ok;
            error_code_ = s.error_code;
            mega_pan_deg_ = s.pan_deg;
            mega_tilt_deg_ = s.tilt_deg;
            last_status_ms_ = now_ms;
            have_status_ = true;
            ++status_count_;
            break;
        }
        default:
            break;  // Mega'dan başka tip beklemiyoruz; yoksay
    }
}

bool UartLink::transportOpen() const {
    return transport_ && transport_->isOpen();
}

bool UartLink::connected(uint32_t now_ms) const {
    return have_status_ && (now_ms - last_status_ms_) <= kStatusTimeoutMs;
}

bool UartLink::megaReady(uint32_t now_ms) const {
    return connected(now_ms) && system_ok_ == 1;
}

}  // namespace sancak
