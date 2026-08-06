// Ortak protokolün beyin tarafından da aynı şekilde çözüldüğünü doğrular
// (Mega tarafındaki gomulu/test/test_protocol ile aynı çerçeveler).
#include <catch2/catch_test_macros.hpp>

#include <cstring>

#include "protocol/FrameParser.h"

TEST_CASE("Ortak protokol: Aim cercevesi gidis-donus") {
    AimPayload out{12.5f, -3.25f, 10.0f};
    uint8_t buf[64];
    const size_t n = FrameParser::buildFrame(buf, sizeof(buf), MsgType::Aim,
                                             reinterpret_cast<const uint8_t*>(&out), sizeof(out));
    REQUIRE(n == sizeof(AimPayload) + 6);

    FrameParser parser;
    bool got = false;
    for (size_t i = 0; i < n; ++i) got = parser.feed(buf[i], 0);
    REQUIRE(got);
    CHECK(parser.frame().type == MsgType::Aim);

    AimPayload in{};
    std::memcpy(&in, parser.frame().payload, sizeof(in));
    CHECK(in.pan_deg == 12.5f);
    CHECK(in.tilt_deg == -3.25f);
}

TEST_CASE("Ortak protokol: CRC hatasi reddedilir") {
    TriggerPayload out{1};
    uint8_t buf[64];
    const size_t n = FrameParser::buildFrame(buf, sizeof(buf), MsgType::Trigger,
                                             reinterpret_cast<const uint8_t*>(&out), sizeof(out));
    buf[n - 1] ^= 0x01;  // CRC boz

    FrameParser parser;
    bool got = false;
    for (size_t i = 0; i < n; ++i) got |= parser.feed(buf[i], 0);
    CHECK_FALSE(got);
}
