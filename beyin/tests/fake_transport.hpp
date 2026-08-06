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

    // Mega'dan Status paketi kuyrukla
    void queueStatus(uint8_t ok, uint16_t err) {
        StatusPayload s{};
        s.system_ok = ok;
        s.error_code = err;
        uint8_t buf[64];
        const size_t n = FrameParser::buildFrame(
            buf, sizeof(buf), MsgType::Status,
            reinterpret_cast<const uint8_t*>(&s), sizeof(s));
        rx_.insert(rx_.end(), buf, buf + n);
    }

    void queueGarbage() {
        const uint8_t junk[] = {0x00, 0x55, 0x13, 0xAA, 0xFF, 0x42};
        rx_.insert(rx_.end(), junk, junk + sizeof(junk));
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
