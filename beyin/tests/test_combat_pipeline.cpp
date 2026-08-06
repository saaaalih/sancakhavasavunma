// CombatPipeline entegrasyon testleri — FakeTransport üzerinden Mega simülasyonu.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cstring>
#include <vector>

#include "fake_transport.hpp"
#include "sancak/combat_pipeline.hpp"

using namespace sancak;
using sancak::test::LinkRig;
using Catch::Matchers::WithinAbs;

namespace {

struct PipeRig {
    PipeRig() : pipeline(PipelineCfg::defaults(), *link_rig.link) {
        pipeline.setAutonomous(true);
    }
    // Mega'yı "hazır" yap; açı geri beslemesi = son komutlanan açı
    // (kusursuz/anında ulaşan taret varsayımı — kapalı döngüyü kapatır).
    void megaReadyAt(uint32_t now) {
        float pan = 0.0f, tilt = 0.0f;
        link_rig.fake->lastCommandedAim(pan, tilt);  // henüz komut yoksa 0
        link_rig.fake->queueStatus(1, 0, pan, tilt);
        link_rig.link->poll(now);
    }
    LinkRig link_rig;
    CombatPipeline pipeline;
};

TargetSnapshot foeDrone(int id = 1, float dist = 9.0f, float ax = 320.0f, float ay = 240.0f) {
    TargetSnapshot t;
    t.id = id;
    t.cls = TargetClass::Drone;
    t.aff = Affiliation::Foe;
    t.distance_m = dist;
    t.aim_x_px = ax;
    t.aim_y_px = ay;
    t.visible = true;
    return t;
}

}  // namespace

TEST_CASE("Mega hazir degilken angajmana girilmez, Aim gonderilmez") {
    PipeRig r;  // hiç Status yok → megaReady false
    auto res = r.pipeline.step({foeDrone()}, true, 0);
    CHECK(res.mega_ready == false);
    CHECK(res.state == CombatState::Idle);
    CHECK(res.aim_sent == false);

    // Keepalive yine de çalışmalı (Mega'nın bekçisi için)
    r.pipeline.step({foeDrone()}, true, 150);
    auto types = r.link_rig.fake->drainSentTypes();
    bool has_trigger_keepalive = false;
    for (auto ty : types) {
        if (ty == MsgType::Trigger) has_trigger_keepalive = true;
    }
    CHECK(has_trigger_keepalive);
}

TEST_CASE("Hedef sagda: pozitif pan komutu uretilir ve Aim gider") {
    PipeRig r;
    r.megaReadyAt(0);
    std::vector<TargetSnapshot> t{foeDrone(1, 9.0f, 420.0f, 240.0f)};  // 100px sağda

    r.pipeline.step(t, true, 0);  // Idle→Searching
    // Searching→Tracking: hedef kilitlenir ve İLK nişan bu adımda gönderilir
    auto res = r.pipeline.step(t, true, 10);
    REQUIRE(res.aim_sent);
    // 100px * 60°/640px = 9.375° sağa (lead=0: hedef durağan)
    // (Açık döngü: sonraki adımlarda statik sentetik karede açı birikir;
    //  gerçekte taret döndükçe hedef merkeze gelir ve sapma düşer.)
    CHECK_THAT(res.pan_cmd_deg, WithinAbs(9.375f, 0.01f));
    CHECK(res.pan_cmd_deg > 0.0f);

    auto types = r.link_rig.fake->drainSentTypes();
    bool has_aim = false;
    for (auto ty : types) {
        if (ty == MsgType::Aim) has_aim = true;
    }
    CHECK(has_aim);
}

TEST_CASE("Balistik: uzak hedefte tilt yukari duzeltilir (yercekimi)") {
    PipeRig r;
    r.megaReadyAt(0);
    // Tam merkezde 15m hedef: ham sapma 0 ama düşüş telafisi tilt'i YUKARI itmeli
    std::vector<TargetSnapshot> t{foeDrone(1, 15.0f, 320.0f, 240.0f)};
    r.pipeline.step(t, true, 0);
    r.pipeline.step(t, true, 10);
    auto res = r.pipeline.step(t, true, 20);
    REQUIRE(res.aim_sent);
    CHECK(res.tilt_cmd_deg > 0.0f);  // yukarı (drop telafisi > paralaks)
}

TEST_CASE("Geofence kelepce: hedef alan disini gosterse de komut sinirda kalir") {
    PipeRig r;
    r.megaReadyAt(0);
    // Aşırı sağda hedef → pan sınırını zorla (tek adımda 9.4° gider,
    // adım adım ilerletip sınıra dayanmasını izle)
    std::vector<TargetSnapshot> t{foeDrone(1, 9.0f, 640.0f, 240.0f)};  // en sağ kenar
    uint32_t now = 0;
    for (int i = 0; i < 40; ++i) {
        r.megaReadyAt(now);
        r.pipeline.step(t, true, now);
        now += 50;
    }
    CHECK(r.pipeline.currentPanDeg() <= 90.0f + 1e-3f);
    CHECK_THAT(r.pipeline.currentPanDeg(), WithinAbs(90.0f, 0.5f));  // sınırda dayandı
}

TEST_CASE("Tam angajman: sonumleme sonrasi Trigger(1), burst bitince Trigger(0)") {
    PipeRig r;
    std::vector<TargetSnapshot> t{foeDrone()};  // merkezde, 9m
    uint32_t now = 0;

    // 2 saniye boyunca 50ms adımlarla (20Hz) koştur; Mega'yı taze tut
    bool fired = false;
    uint32_t fire_start = 0, fire_end = 0;
    for (; now <= 2500; now += 50) {
        r.megaReadyAt(now);
        auto res = r.pipeline.step(t, true, now);
        if (res.fire && !fired) {
            fired = true;
            fire_start = now;
        }
        if (fired && !res.fire && fire_end == 0) fire_end = now;
    }
    REQUIRE(fired);
    // Sönümleme: en erken ~150ms sonra ateş başlamalı (Engaging'e geçiş ~100ms)
    CHECK(fire_start >= 150);
    // Burst ~500ms sürmeli (50ms adım payıyla)
    CHECK(fire_end - fire_start >= 450);
    CHECK(fire_end - fire_start <= 600);

    // Mega'ya gerçekten Trigger(1) ve Trigger(0) gitti mi?
    auto types = r.link_rig.fake->drainSentTypes();
    bool saw_fire_on = false, saw_fire_off_after = false;
    for (const auto& f : r.link_rig.fake->last_frames_) {
        if (f.type == MsgType::Trigger) {
            TriggerPayload p{};
            std::memcpy(&p, f.payload, sizeof(p));
            if (p.fire == 1) saw_fire_on = true;
            if (p.fire == 0 && saw_fire_on) saw_fire_off_after = true;
        }
    }
    CHECK(saw_fire_on);
    CHECK(saw_fire_off_after);
}

TEST_CASE("Kare bekcisi: 500ms kare gelmezse SafeLock + Mega'ya bildirim") {
    PipeRig r;
    r.megaReadyAt(0);
    std::vector<TargetSnapshot> t{foeDrone()};
    r.pipeline.step(t, true, 0);  // geçerli kare

    // Kamera koptu: 600ms boyunca geçersiz kareler
    r.megaReadyAt(300);
    r.pipeline.step({}, false, 300);
    r.megaReadyAt(700);
    auto res = r.pipeline.step({}, false, 700);  // 700ms > 500ms bekçi
    CHECK(res.state == CombatState::SafeLock);

    bool saw_safelock = false;
    r.link_rig.fake->drainSentTypes();
    for (const auto& f : r.link_rig.fake->last_frames_) {
        if (f.type == MsgType::SafeLock) {
            SafeLockPayload p{};
            std::memcpy(&p, f.payload, sizeof(p));
            if (p.enable == 1) saw_safelock = true;
        }
    }
    CHECK(saw_safelock);
}

TEST_CASE("Kapali dongu: nisan Mega'nin bildirdigi gercek aciya gore hesaplanir") {
    PipeRig r;
    // Mega taretin GERÇEKTE 20° sağda olduğunu bildirir (komuttan bağımsız)
    r.link_rig.fake->queueStatus(1, 0, 20.0f, 5.0f);
    r.link_rig.link->poll(0);
    CHECK_THAT(r.link_rig.link->megaPanDeg(), WithinAbs(20.0f, 1e-3f));

    // Hedef tam merkezde (dx=0): komut = mevcut gerçek açı olmalı (0 değil 20)
    std::vector<TargetSnapshot> t{foeDrone(1, 9.0f, 320.0f, 240.0f)};
    r.pipeline.step(t, true, 0);   // Searching
    auto res = r.pipeline.step(t, true, 10);  // Tracking + aim
    REQUIRE(res.aim_sent);
    // Merkezdeki hedef için pan komutu ~20° (gerçek açıyı korur), 0 değil
    CHECK_THAT(res.pan_cmd_deg, WithinAbs(20.0f, 0.1f));
}

TEST_CASE("v1 (eski) Status paketi reddedilir, cokme yok") {
    PipeRig r;
    // v1 formatı: 3 baytlık payload (system_ok=1 + error_code=0), len=3
    // Elle serileştir (struct hizalamasına güvenme)
    uint8_t v1_payload[3] = {1, 0, 0};  // ok=1, err=0 (little-endian u16)
    uint8_t buf[32];
    const size_t n = FrameParser::buildFrame(buf, sizeof(buf), MsgType::Status,
                                             v1_payload, sizeof(v1_payload));
    r.link_rig.fake->queueRaw(buf, n);
    r.link_rig.link->poll(0);
    // len != sizeof(StatusPayload v2) → paket yok sayılır, hazır olmaz
    CHECK(r.link_rig.link->statusCount() == 0);
    CHECK_FALSE(r.link_rig.link->megaReady(0));

    // Ardından geçerli v2 gelince normal çalışır (parser çökmedi)
    r.link_rig.fake->queueStatus(1, 0, 0, 0);
    r.link_rig.link->poll(10);
    CHECK(r.link_rig.link->megaReady(10));
}

TEST_CASE("Mega E-Stop bildirirse pipeline SafeLock'a gecer") {
    PipeRig r;
    r.link_rig.fake->queueStatus(0, statusbits::kEstop);
    r.link_rig.link->poll(0);
    auto res = r.pipeline.step({foeDrone()}, true, 0);
    CHECK(res.state == CombatState::SafeLock);
    CHECK(res.fire == false);
}
