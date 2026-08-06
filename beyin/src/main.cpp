// SANCAK Beyin — ana giriş noktası
//
// Şu an: donanımsız SİMÜLASYON demosu — sahte bir Mega + yaklaşan düşman
// drone senaryosuyla pipeline'ın tüm durum geçişlerini gösterir.
//   ./sancak_beyin           → simülasyonu koştur
//
// Yol haritası (modüller referans/arkadas_repo/raspi'den taşınacak):
//  [x] UartLink → ortak/protocol ile Mega haberleşmesi (keepalive + Status izleme)
//  [x] CombatStateMachine (KTR 6 durum) + TriggerDiscipline (15px/150ms/500/1000)
//  [x] CombatPipeline → nişan çözümü (lead+düşüş+paralaks) + geofence + UART çıkışı
//  [ ] ConfigManager → YAML konfigürasyon
//  [ ] CameraController + görüntü işleme (önce Python prototipte doğrulanacak)
//  [ ] SNK1 UDP video + SNK2 TCP telemetri + GCS heartbeat (500ms/1500ms)
//  [ ] Sentinel Watchdog (SCHED_FIFO)
//  [ ] Gerçek seri port ile Mega'ya bağlanma (openSerialPort("/dev/ttyACM0"))

#include <cstdio>
#include <deque>
#include <memory>
#include <vector>

#include "sancak/combat_pipeline.hpp"

namespace {

using namespace sancak;

// Simüle Mega: yazılanları yutar, 100ms'de bir Status(ok=1) üretir.
class SimMegaTransport final : public ITransport {
public:
    bool isOpen() const override { return true; }

    size_t read(uint8_t* buf, size_t max_len) override {
        size_t n = 0;
        while (n < max_len && !rx_.empty()) {
            buf[n++] = rx_.front();
            rx_.pop_front();
        }
        return n;
    }

    bool write(const uint8_t*, size_t) override { return true; }

    void tickSim(uint32_t now_ms) {
        if (now_ms - last_status_ms_ < 100) return;
        last_status_ms_ = now_ms;
        StatusPayload s{};
        s.system_ok = 1;  // homing bitmiş, hazır Mega
        s.error_code = 0;
        uint8_t buf[64];
        const size_t n = FrameParser::buildFrame(
            buf, sizeof(buf), MsgType::Status,
            reinterpret_cast<const uint8_t*>(&s), sizeof(s));
        rx_.insert(rx_.end(), buf, buf + n);
    }

private:
    std::deque<uint8_t> rx_;
    uint32_t last_status_ms_ = 0;
};

}  // namespace

int main() {
    std::printf("SANCAK Beyin — pipeline simulasyonu (donanimsiz)\n");
    std::printf("Senaryo: dusman drone 18m'den yaklasiyor, gorutunun sagindan merkeze geliyor\n\n");

    auto transport = std::make_unique<SimMegaTransport>();
    SimMegaTransport* sim_mega = transport.get();
    UartLink link(std::move(transport));

    CombatPipeline pipeline(PipelineCfg::defaults(), link);
    pipeline.setAutonomous(true);

    // Senaryo: hedef 18m'den 6m'ye yaklaşır, x=500px'den merkeze süzülür
    TargetSnapshot drone;
    drone.id = 42;
    drone.cls = TargetClass::Drone;
    drone.aff = Affiliation::Unknown;  // IFF ilk karelerde belirsiz
    drone.visible = true;

    CombatState prev_state = CombatState::Idle;
    int shots = 0;

    for (uint32_t now = 0; now <= 6000; now += 50) {  // 20 Hz, 6 saniye
        const float t = (float)now / 6000.0f;
        drone.distance_m = 18.0f - 12.0f * t;              // 18m → 6m
        drone.aim_x_px = 500.0f - 180.0f * (t > 1.f ? 1.f : t);  // 500 → 320 (merkez)
        drone.aim_y_px = 240.0f;
        drone.vx_px_s = -30.0f;
        // IFF: 500ms sonra çoğunluk oylaması "DÜŞMAN" dedi (görü katmanı simülasyonu)
        if (now >= 500) drone.aff = Affiliation::Foe;

        sim_mega->tickSim(now);
        const auto r = pipeline.step({drone}, true, now);

        if (r.state != prev_state) {
            std::printf("[%5u ms] %-9s -> %-9s  (hedef #%d, %.1fm, sapma %.0fpx)\n",
                        now, toString(prev_state), toString(r.state), r.target_id,
                        (double)drone.distance_m, (double)r.aim_error_px);
            prev_state = r.state;
            if (r.state == CombatState::Firing) ++shots;
        }
        if (r.fire && r.state == CombatState::Firing && (now % 250) == 0) {
            std::printf("[%5u ms]   >> ATES! pan=%.2f tilt=%.2f mesafe=%.1fm\n", now,
                        (double)r.pan_cmd_deg, (double)r.tilt_cmd_deg,
                        (double)drone.distance_m);
        }
    }

    std::printf("\nSimulasyon bitti: %d burst atildi.\n", shots);
    return 0;
}
