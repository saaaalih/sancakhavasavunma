// UartLink testleri — FakeTransport ile donanımsız.
// Mega tarafının davranışı (gomulu/src/main.cpp) burada simüle edilir:
// Status üretir, Aim/Trigger tüketir.
#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <deque>
#include <vector>

#include "protocol/StatusBits.h"

#include "sancak/uart_link.hpp"

using namespace sancak;

namespace {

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

    // Test yardımcıları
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

    // Mega gibi tx akışını çöz: gönderilen çerçeve tiplerini sırayla döndür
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

// UartLink'e sahte taşıma verip ham işaretçiyi elde tut
struct Rig {
    Rig() {
        auto t = std::make_unique<FakeTransport>();
        fake = t.get();
        link = std::make_unique<UartLink>(std::move(t));
    }
    FakeTransport* fake;
    std::unique_ptr<UartLink> link;
};

}  // namespace

TEST_CASE("sendAim dogru cerceve uretir") {
    Rig r;
    r.link->sendAim(30.0f, -5.0f, 12.0f, 0);

    auto types = r.fake->drainSentTypes();
    REQUIRE(types.size() == 1);
    CHECK(types[0] == MsgType::Aim);

    AimPayload p{};
    std::memcpy(&p, r.fake->last_frames_[0].payload, sizeof(p));
    CHECK(p.pan_deg == 30.0f);
    CHECK(p.tilt_deg == -5.0f);
    CHECK(p.distance_m == 12.0f);
}

TEST_CASE("Status alinip Mega durumu izlenir (el sikisma)") {
    Rig r;

    // Baslangic: hic status yok
    CHECK_FALSE(r.link->connected(0));
    CHECK_FALSE(r.link->megaReady(0));

    // Mega homing'de: ok=0, homing biti
    r.fake->queueStatus(0, statusbits::kHomingActive | statusbits::kCommsLost);
    r.link->poll(100);
    CHECK(r.link->connected(100));
    CHECK(r.link->homingActive());
    CHECK_FALSE(r.link->megaReady(100));  // homing bitmeden hazir degil

    // Homing bitti, Mega hazir
    r.fake->queueStatus(1, 0);
    r.link->poll(200);
    CHECK(r.link->megaReady(200));
    CHECK_FALSE(r.link->homingActive());
    CHECK(r.link->statusCount() == 2);
}

TEST_CASE("Status kesilirse baglanti kopuk sayilir") {
    Rig r;
    r.fake->queueStatus(1, 0);
    r.link->poll(1000);
    CHECK(r.link->megaReady(1000));

    // 500ms icinde hala bagli
    CHECK(r.link->connected(1400));
    // 500ms asildi: kopuk + hazir degil
    CHECK_FALSE(r.link->connected(1600));
    CHECK_FALSE(r.link->megaReady(1600));
}

TEST_CASE("Fault ve E-Stop bitleri okunur") {
    Rig r;
    r.fake->queueStatus(0, statusbits::kFault | statusbits::kEstop);
    r.link->poll(0);
    CHECK(r.link->faulted());
    CHECK(r.link->estopped());
    CHECK_FALSE(r.link->megaReady(0));
}

TEST_CASE("Keepalive: Aim yokken zararsiz Trigger(0) atar") {
    Rig r;
    r.link->tick(0);  // last_tx=0'dan 0ms gecti: henuz gondermez... ilk tick
    r.link->tick(150);  // 100ms asildi → kalp atisi
    auto types = r.fake->drainSentTypes();
    REQUIRE(types.size() >= 1);
    CHECK(types.back() == MsgType::Trigger);

    TriggerPayload t{};
    std::memcpy(&t, r.fake->last_frames_.back().payload, sizeof(t));
    CHECK(t.fire == 0);  // ASLA atesli keepalive olmaz
}

TEST_CASE("Keepalive: son Aim'i tekrarlar, 100ms bosluk birakmaz") {
    Rig r;
    r.link->sendAim(10.0f, 5.0f, 8.0f, 1000);
    r.fake->drainSentTypes();  // ilk gonderimi temizle

    r.link->tick(1050);  // 50ms: erken, gonderim yok
    CHECK(r.fake->drainSentTypes().empty());

    r.link->tick(1120);  // 120ms: keepalive → Aim tekrari
    auto types = r.fake->drainSentTypes();
    REQUIRE(types.size() == 1);
    CHECK(types[0] == MsgType::Aim);

    AimPayload p{};
    std::memcpy(&p, r.fake->last_frames_.back().payload, sizeof(p));
    CHECK(p.pan_deg == 10.0f);  // aynen tekrarlandi
}

TEST_CASE("Keepalive: aktif atis varsa Trigger(1) de tazelenir") {
    Rig r;
    r.link->sendAim(0.0f, 0.0f, 5.0f, 0);
    r.link->sendTrigger(true, 10);
    r.fake->drainSentTypes();

    r.link->tick(200);  // keepalive
    auto types = r.fake->drainSentTypes();
    REQUIRE(types.size() == 2);
    CHECK(types[0] == MsgType::Aim);
    CHECK(types[1] == MsgType::Trigger);
}

TEST_CASE("Cop veriden sonra Status yine cozulur (resync)") {
    Rig r;
    r.fake->queueGarbage();
    r.fake->queueStatus(1, 0);
    r.fake->queueGarbage();
    r.link->poll(50);
    CHECK(r.link->megaReady(50));
    CHECK(r.link->statusCount() == 1);
}

TEST_CASE("Kapali transport: gonderim sessizce atlanir, cokme yok") {
    Rig r;
    r.fake->open_ = false;
    r.link->sendAim(1.0f, 2.0f, 3.0f, 0);
    r.link->tick(500);
    r.link->poll(500);
    CHECK_FALSE(r.link->transportOpen());
    CHECK(r.fake->drainSentTypes().empty());
}
