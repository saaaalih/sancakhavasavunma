// SANCAK Beyin — ana giriş noktası (iskelet)
//
// Yol haritası (modüller referans/arkadas_repo/raspi'den taşınacak):
//  [ ] ConfigManager  → YAML konfigürasyon
//  [ ] CameraController → kamera / --video replay modu (yarım kalan kısım tamamlanacak)
//  [ ] YoloDetector / BalloonSegmentor / TargetTracker (görüntü işleme; önce Python prototipte doğrulanacak)
//  [ ] CombatStateMachine → KTR'deki 6 duruma genişletilecek (Idle/Searching/Tracking/Engaging/Firing/SafeLock)
//  [ ] TriggerController → burst/cooldown karar mantığı BURADA (Mega'da yalnız donanımsal emniyet)
//  [x] UartLink → ortak/protocol ile Mega haberleşmesi (keepalive + Status izleme)
//  [ ] SNK1 UDP video + SNK2 TCP telemetri + heartbeat (500ms/1500ms)
//  [ ] Sentinel Watchdog (SCHED_FIFO)

#include <iostream>

#include "sancak/ballistics.hpp"

int main() {
    std::cout << "SANCAK Beyin iskeleti - v0.1\n";

    // Duman testi: balistik çekirdeği çalışıyor mu?
    sancak::BallisticsConfig cfg;
    const float drop = sancak::gravityDropM(15.0f, cfg);
    std::cout << "15m hedefte yercekimi dususu: " << drop * 100.0f << " cm\n";
    return 0;
}
