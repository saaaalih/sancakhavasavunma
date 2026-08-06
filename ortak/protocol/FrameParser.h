#pragma once

// SANCAK ortak UART çerçeve ayrıştırıcısı (Arduino + Linux/PC uyumlu, heap kullanmaz).
// Çerçeve: 0x55 0xAA Type(1) Len(1) Payload(N) CRC16(2, big-endian)
// CRC: CRC-16/CCITT-FALSE, H1..Payload dahil (bkz. ProtocolDef.h)
//
// Kullanım:
//   FrameParser p;
//   p.feed(byte, now_ms);          // her gelen bayt için
//   if (p.hasFrame()) { p.frame() ... p.consume(); }
//
// Kurallar (ARDUINO_GELISTIRICI_NOTLARI.md):
// - Header dışı bayt → resync (başa dön)
// - CRC hatası → paket atılır, başa dön
// - Paket ortasında kTimeoutMs sessizlik → parser reset

#include "ProtocolDef.h"

class FrameParser {
public:
    static const uint8_t kMaxPayload = 32;
    static const uint32_t kTimeoutMs = 100;

    struct Frame {
        uint8_t type = 0;
        uint8_t len = 0;
        uint8_t payload[kMaxPayload] = {};
    };

    void reset() {
        state_ = State::WaitH1;
        idx_ = 0;
    }

    // Bir bayt işle. Tam ve doğrulanmış çerçeve oluştuysa true döner.
    bool feed(uint8_t b, uint32_t now_ms) {
        if (state_ != State::WaitH1 && (now_ms - last_byte_ms_) > kTimeoutMs) {
            reset();
        }
        last_byte_ms_ = now_ms;

        switch (state_) {
            case State::WaitH1:
                if (b == UART_H1) state_ = State::WaitH2;
                break;
            case State::WaitH2:
                if (b == UART_H2) {
                    crc_ = 0xFFFFu;
                    crc_ = crc16_ccitt_false_update(crc_, UART_H1);
                    crc_ = crc16_ccitt_false_update(crc_, UART_H2);
                    state_ = State::Type;
                } else {
                    // resync: bu bayt yeni bir H1 olabilir
                    state_ = (b == UART_H1) ? State::WaitH2 : State::WaitH1;
                }
                break;
            case State::Type:
                frame_.type = b;
                crc_ = crc16_ccitt_false_update(crc_, b);
                state_ = State::Len;
                break;
            case State::Len:
                if (b > kMaxPayload) { reset(); break; }
                frame_.len = b;
                crc_ = crc16_ccitt_false_update(crc_, b);
                idx_ = 0;
                state_ = (b == 0) ? State::CrcHi : State::Payload;
                break;
            case State::Payload:
                frame_.payload[idx_++] = b;
                crc_ = crc16_ccitt_false_update(crc_, b);
                if (idx_ >= frame_.len) state_ = State::CrcHi;
                break;
            case State::CrcHi:
                rx_crc_ = (uint16_t)(b << 8);
                state_ = State::CrcLo;
                break;
            case State::CrcLo:
                rx_crc_ |= b;
                if (rx_crc_ == crc_) {
                    has_frame_ = true;
                    state_ = State::WaitH1;
                    return true;
                }
                reset();  // CRC hatası: paketi at, header-resync
                break;
        }
        return false;
    }

    bool hasFrame() const { return has_frame_; }
    const Frame& frame() const { return frame_; }
    void consume() { has_frame_ = false; }

    // Gönderim yardımcı: buf'a tam çerçeve yazar, toplam uzunluğu döner (0 = sığmadı).
    // buf en az len+6 bayt olmalı.
    static size_t buildFrame(uint8_t* buf, size_t buf_size,
                             uint8_t type, const uint8_t* payload, uint8_t len) {
        const size_t total = (size_t)len + 6;
        if (buf_size < total) return 0;
        buf[0] = UART_H1;
        buf[1] = UART_H2;
        buf[2] = type;
        buf[3] = len;
        for (uint8_t i = 0; i < len; ++i) buf[4 + i] = payload[i];
        const uint16_t crc = crc16_ccitt_false(buf, 4 + (size_t)len);
        buf[4 + len] = (uint8_t)(crc >> 8);   // big-endian: önce yüksek bayt
        buf[5 + len] = (uint8_t)(crc & 0xFF);
        return total;
    }

private:
    enum class State : uint8_t { WaitH1, WaitH2, Type, Len, Payload, CrcHi, CrcLo };

    State state_ = State::WaitH1;
    Frame frame_;
    uint8_t idx_ = 0;
    uint16_t crc_ = 0xFFFFu;
    uint16_t rx_crc_ = 0;
    uint32_t last_byte_ms_ = 0;
    bool has_frame_ = false;
};
