#pragma once

#include <stdint.h>

// StatusPayload.error_code bit tanımları — TEK KAYNAK.
// Mega (gomulu) üretir, Beyin (UartLink) yorumlar.
// Yeni bit eklerken iki tarafın da davranışını gözden geçir.
namespace statusbits {

constexpr uint16_t kEstop = 0x0001;         // E-Stop basılı (kalıcı, reset gerekir)
constexpr uint16_t kCommsLost = 0x0002;     // Mega beyinden paket alamıyor
constexpr uint16_t kSoftLock = 0x0004;      // SafeLock komutu aktif
constexpr uint16_t kLimitPan = 0x0008;      // pan limit switch basılı
constexpr uint16_t kLimitTilt = 0x0010;     // tilt limit switch basılı
constexpr uint16_t kHomingActive = 0x0020;  // homing sürüyor (Aim henüz kabul edilmez)
constexpr uint16_t kFault = 0x0040;         // kalıcı arıza (homing başarısız vb.), reset gerekir

}  // namespace statusbits
