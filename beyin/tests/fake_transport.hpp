#pragma once

// Test yardımcısı: bellek-içi sahte taşıma + UartLink kurulum düzeneği.
// Mega tarafının davranışı (Status üretme) buradan simüle edilir.

#include <cstring>
#include <deque>
#include <memory>
#include <vector>

#include "sancak/uart_link.hpp"

namespace sancak::test {

class FakeTransport final : public ITransport {
public:
    bool isOpen() const override { return open_; }

    size_t read(uint8_t* buf, size_t max_len) override {
        size_t n = 0;
        while (n < max_len && !rx_.empty()) {
            buf[n++] = rx_.front();
            rx_.pop_front();
        }
        return n;
    }

    bool write(const uint8_t* data, size_t len) override {
        tx_.insert(tx_.end(), data, data + len);
        return true;
    }

    // Mega'dan Status paketi kuyrukla (v2: açı geri beslemesi dahil)
    void queueStatus(uint8_t ok, uint16_t err, float pan_deg = 0.0f, float tilt_deg = 0.0f) {
        StatusPayload s{};
        s.system_ok = ok;
        s.error_code = err;
        s.pan_deg = pan_deg;
        s.tilt_deg = tilt_deg;
        uint8_t buf[64];
        const size_t n = FrameParser::buildFrame(
            buf, sizeof(buf), MsgType::Status,
            reinterpret_cast<const uint8_t*>(&s), sizeof(s));
        rx_.insert(rx_.end(), buf, buf + n);
    }

    // Gönderilen son Aim komutundaki açıyı oku (Mega'nın "anında ulaştığını"
    // simüle etmek için Status'a geri beslenebilir — gerçekçi kapalı döngü).
    bool lastCommandedAim(float& pan, float& tilt) {
        FrameParser p;
        bool found = false;
        for (uint8_t b : tx_) {
            if (p.feed(b, 0)) {
                if (p.frame().type == MsgType::Aim &&
                    p.frame().len == sizeof(AimPayload)) {
                    AimPayload a{};
                    std::memcpy(&a, p.frame().payload, sizeof(a));
                    pan = a.pan_deg;
                    tilt = a.tilt_deg;
                    found = true;
                }
                p.consume();
            }
        }
        return found;
    }

    void queueGarbage() {
        const uint8_t junk[] = {0x00, 0x55, 0x13, 0xAA, 0xFF, 0x42};
        rx_.insert(rx_.end(), junk, junk + sizeof(junk));
    }

    // Ham bayt enjekte et (sürüm uyumsuzluğu / bozuk çerçeve testleri için)
    void queueRaw(const uint8_t* data, size_t len) {
        rx_.insert(rx_.end(), data, data + len);
    }

    // Gönderilen baytları Mega gibi çöz: çerçeve tiplerini sırayla döndür,
    // çerçevelerin kendisi last_frames_'te birikir
    std::vector<uint8_t> drainSentTypes() {
        FrameParser p;
        std::vector<uint8_t> types;
        for (uint8_t b : tx_) {
            if (p.feed(b, 0)) {
                types.push_back(p.frame().type);
                last_frames_.push_back(p.frame());
                p.consume();
            }
        }
        tx_.clear();
        return types;
    }

    std::vector<FrameParser::Frame> last_frames_;
    bool open_ = true;

private:
    std::deque<uint8_t> rx_;
    std::vector<uint8_t> tx_;
};

// UartLink + sahte taşıma düzeneği
struct LinkRig {
    LinkRig() {
        auto t = std::make_unique<FakeTransport>();
        fake = t.get();
        link = std::make_unique<UartLink>(std::move(t));
    }
    FakeTransport* fake;
    std::unique_ptr<UartLink> link;
};

}  // namespace sancak::test
