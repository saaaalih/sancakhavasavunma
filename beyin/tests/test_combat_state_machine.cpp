#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "sancak/combat_state_machine.hpp"

using namespace sancak;

namespace {

TargetSnapshot foeDrone(int id = 1, float dist = 8.0f, float ax = 320.0f, float ay = 240.0f) {
    TargetSnapshot t;
    t.id = id;
    t.cls = TargetClass::Drone;
    t.aff = Affiliation::Foe;
    t.distance_m = dist;
    t.aim_x_px = ax;  // 640x480 için merkez = (320,240)
    t.aim_y_px = ay;
    t.visible = true;
    return t;
}

}  // namespace

TEST_CASE("Otonom kapaliyken Idle'da kalir") {
    CombatStateMachine sm(PipelineCfg::defaults());
    auto d = sm.update(0, false, false, {foeDrone()});
    CHECK(d.state == CombatState::Idle);
    CHECK(d.fire == false);
}

TEST_CASE("Tam angajman dizisi: Idle->...->Firing->Cooldown->Searching (imha)") {
    CombatStateMachine sm(PipelineCfg::defaults());
    std::vector<TargetSnapshot> t{foeDrone()};  // tam merkezde, sapma 0

    // Idle → Searching
    CHECK(sm.update(0, true, false, t).state == CombatState::Searching);
    // Searching → Tracking (hedef seçildi)
    auto d = sm.update(10, true, false, t);
    CHECK(d.state == CombatState::Tracking);
    CHECK(d.target_id == 1);
    // Tracking → Engaging (düşman + menzilde + görünür)
    CHECK(sm.update(20, true, false, t).state == CombatState::Engaging);
    // Engaging: 150ms sönümleme dolmadan ateş YOK
    CHECK(sm.update(100, true, false, t).fire == false);
    // 150ms doldu → Firing
    d = sm.update(200, true, false, t);
    CHECK(d.state == CombatState::Firing);
    CHECK(d.fire == true);
    // Burst içinde ateş devam
    CHECK(sm.update(400, true, false, t).fire == true);
    // 500ms burst doldu → Cooldown, ateş kesildi
    d = sm.update(750, true, false, t);
    CHECK(d.state == CombatState::Cooldown);
    CHECK(d.fire == false);
    // Cooldown içinde ateş yasak
    CHECK(sm.update(1200, true, false, t).fire == false);
    // Cooldown bitti + hedef listeden düştü (imha) → Searching
    d = sm.update(1800, true, false, {});
    CHECK(d.state == CombatState::Searching);
    CHECK(d.target_id == -1);
}

TEST_CASE("Cooldown sonrasi hedef hala sahadaysa Tracking'e doner") {
    CombatStateMachine sm(PipelineCfg::defaults());
    std::vector<TargetSnapshot> t{foeDrone()};
    sm.update(0, true, false, t);    // Searching
    sm.update(10, true, false, t);   // Tracking
    sm.update(20, true, false, t);   // Engaging
    sm.update(200, true, false, t);  // Firing (150ms + pay)
    sm.update(750, true, false, t);  // Cooldown
    auto d = sm.update(1800, true, false, t);
    CHECK(d.state == CombatState::Tracking);  // iska: tekrar dene
    CHECK(d.target_id == 1);
}

TEST_CASE("Dost hedef ASLA angaje edilmez") {
    CombatStateMachine sm(PipelineCfg::defaults());
    auto friendly = foeDrone(7);
    friendly.aff = Affiliation::Friend;
    std::vector<TargetSnapshot> t{friendly};

    sm.update(0, true, false, t);  // Idle → Searching
    // Dost tek hedef: seçilmez, Searching'de kalır
    auto d = sm.update(10, true, false, t);
    CHECK(d.state == CombatState::Searching);
    CHECK(d.target_id == -1);
}

TEST_CASE("Unknown IFF: izlenir ama Engaging'e gecmez") {
    CombatStateMachine sm(PipelineCfg::defaults());
    auto unknown = foeDrone(3);
    unknown.aff = Affiliation::Unknown;
    std::vector<TargetSnapshot> t{unknown};

    sm.update(0, true, false, t);
    CHECK(sm.update(10, true, false, t).state == CombatState::Tracking);
    // IFF kesinleşmeden angajman yok
    CHECK(sm.update(500, true, false, t).state == CombatState::Tracking);
    // IFF DÜŞMAN kesinleşti → Engaging
    t[0].aff = Affiliation::Foe;
    CHECK(sm.update(510, true, false, t).state == CombatState::Engaging);
}

TEST_CASE("Menzil penceresi: F-16 10m altinda angaje edilmez (KTR Asama-3)") {
    CombatStateMachine sm(PipelineCfg::defaults());
    auto f16 = foeDrone(2, 8.0f);  // 8m: F-16 penceresi 10-15m DIŞI
    f16.cls = TargetClass::F16;
    std::vector<TargetSnapshot> t{f16};

    sm.update(0, true, false, t);
    sm.update(10, true, false, t);  // Tracking
    CHECK(sm.update(20, true, false, t).state == CombatState::Tracking);  // bekle
    // 12m'ye girdi → Engaging
    t[0].distance_m = 12.0f;
    CHECK(sm.update(30, true, false, t).state == CombatState::Engaging);
}

TEST_CASE("Oncelik: balistik fuze > F-16 (dusuk sayi once)") {
    CombatStateMachine sm(PipelineCfg::defaults());
    auto f16 = foeDrone(1, 12.0f);
    f16.cls = TargetClass::F16;
    auto bm = foeDrone(2, 14.0f);
    bm.cls = TargetClass::BallisticMissile;
    std::vector<TargetSnapshot> t{f16, bm};

    sm.update(0, true, false, t);
    auto d = sm.update(10, true, false, t);
    CHECK(d.target_id == 2);  // füze daha uzak ama öncelikli
}

TEST_CASE("Coasting (gorunmeyen) hedefe ates edilmez") {
    CombatStateMachine sm(PipelineCfg::defaults());
    std::vector<TargetSnapshot> t{foeDrone()};
    sm.update(0, true, false, t);
    sm.update(10, true, false, t);   // Tracking
    sm.update(20, true, false, t);   // Engaging
    // Hedef occlusion'a girdi: takipçi tahmin ediyor ama görünmüyor
    t[0].visible = false;
    auto d = sm.update(100, true, false, t);
    CHECK(d.state == CombatState::Tracking);  // Engaging iptal
    CHECK(d.fire == false);
}

TEST_CASE("Sonumleme sayaci sapma buyuyunce sifirlanir") {
    CombatStateMachine sm(PipelineCfg::defaults());
    std::vector<TargetSnapshot> t{foeDrone()};
    sm.update(0, true, false, t);
    sm.update(10, true, false, t);
    sm.update(20, true, false, t);   // Engaging (t=20'de tolerans içinde)
    sm.update(100, true, false, t);  // 80ms birikti
    // Sapma 15px'i aştı: sayaç sıfırlanmalı
    t[0].aim_x_px = 360.0f;  // merkezden 40px
    CHECK(sm.update(140, true, false, t).fire == false);
    t[0].aim_x_px = 320.0f;  // toleransa döndü, sayaç 200'de yeniden başlar
    CHECK(sm.update(200, true, false, t).fire == false);  // sayaç başlangıcı
    CHECK(sm.update(300, true, false, t).fire == false);  // 100ms: yetmez
    CHECK(sm.update(360, true, false, t).fire == true);   // 160ms: ateş
}

TEST_CASE("SafeLock kalicidir ve kilit temizlenince Idle'dan baslar") {
    CombatStateMachine sm(PipelineCfg::defaults());
    std::vector<TargetSnapshot> t{foeDrone()};
    sm.update(0, true, false, t);
    sm.update(10, true, false, t);  // Tracking

    // Emniyet olayı → SafeLock
    CHECK(sm.update(20, true, true, t).state == CombatState::SafeLock);
    // Olay geçti ama kilit KALICI (Phantom Movement önlemi)
    CHECK(sm.update(30, true, false, t).state == CombatState::SafeLock);
    CHECK(sm.update(30, true, false, t).target_id == -1);  // eski kilit taşınmaz

    sm.clearSafeLock();
    CHECK(sm.state() == CombatState::Idle);
}
