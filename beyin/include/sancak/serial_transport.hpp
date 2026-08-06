#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace sancak {

// Bayt taşıma soyutlaması — UartLink'in seri porta doğrudan bağımlılığını keser.
// Üretimde LinuxSerialPort (termios), testlerde FakeTransport kullanılır.
class ITransport {
public:
    virtual ~ITransport() = default;
    virtual bool isOpen() const = 0;
    // Non-blocking okuma: mevcut baytları kopyalar, okunan sayıyı döner (0 = veri yok).
    virtual size_t read(uint8_t* buf, size_t max_len) = 0;
    // Best-effort yazma: tamamı yazılamazsa false.
    virtual bool write(const uint8_t* data, size_t len) = 0;
};

// Gerçek seri portu açar. Linux'ta termios (8N1, raw, non-blocking);
// diğer platformlarda nullptr döner (beyin hedef donanımı RPi/Linux).
std::unique_ptr<ITransport> openSerialPort(const std::string& port, int baud_rate);

}  // namespace sancak
