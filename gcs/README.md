# SANCAK GCS (Yer Kontrol İstasyonu) — C++ ImGui

**KARAR (2026-08-06):** GCS, C++ ImGui/GLFW/OpenGL ile devam edecek (KTR'deki Rust planı iptal).

Bu klasör şimdilik iskelet aşamasında. Çalışan referans uygulama:
`../referans/arkadas_repo/PC/` — VideoReceiver (SNK1 UDP), TelemetryClient (SNK2 TCP),
App.cpp (ImGui panelleri), CsvLogger.

## Taşıma planı
- [ ] CMake iskeleti + ImGui/GLFW bağımlılıkları (vcpkg veya FetchContent)
- [ ] `VideoReceiver` taşı (fragment reassembly gözden geçirilerek)
- [ ] `TelemetryClient` taşı (magic-resync parser)
- [ ] Heartbeat (500ms gönder / 1500ms timeout) EKLE — referans kodda eksik
- [ ] Komut paneli: MODE / IFF / ORDER / GEOFENCE / SET
- [ ] Joystick/WASD girdisi (20Hz sınırı)
