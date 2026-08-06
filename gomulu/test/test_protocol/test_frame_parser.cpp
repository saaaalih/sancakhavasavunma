// FrameParser birim testleri — PC'de çalışır: pio test -e native
#include <unity.h>

#include <cstring>

#include "protocol/FrameParser.h"

namespace {

FrameParser parser;

size_t buildAim(uint8_t* buf, size_t cap, float pan, float tilt, float dist) {
    AimPayload p{pan, tilt, dist};
    return FrameParser::buildFrame(buf, cap, MsgType::Aim,
                                   reinterpret_cast<const uint8_t*>(&p), sizeof(p));
}

}  // namespace

void setUp() { parser.reset(); }
void tearDown() {}

void test_valid_aim_frame_parses() {
    uint8_t buf[64];
    const size_t n = buildAim(buf, sizeof(buf), 12.5f, -3.25f, 10.0f);
    TEST_ASSERT_EQUAL_UINT(sizeof(AimPayload) + 6, n);

    bool got = false;
    for (size_t i = 0; i < n; ++i) got = parser.feed(buf[i], 0);
    TEST_ASSERT_TRUE(got);
    TEST_ASSERT_EQUAL_UINT8(MsgType::Aim, parser.frame().type);

    AimPayload p;
    memcpy(&p, parser.frame().payload, sizeof(p));
    TEST_ASSERT_EQUAL_FLOAT(12.5f, p.pan_deg);
    TEST_ASSERT_EQUAL_FLOAT(-3.25f, p.tilt_deg);
}

void test_corrupt_crc_rejected() {
    uint8_t buf[64];
    const size_t n = buildAim(buf, sizeof(buf), 1.0f, 2.0f, 3.0f);
    buf[6] ^= 0xFF;  // payload'ı boz

    bool got = false;
    for (size_t i = 0; i < n; ++i) got |= parser.feed(buf[i], 0);
    TEST_ASSERT_FALSE(got);
}

void test_resync_after_garbage() {
    uint8_t buf[64];
    const size_t n = buildAim(buf, sizeof(buf), 5.0f, 6.0f, 7.0f);

    bool got = false;
    // önce çöp baytlar
    const uint8_t garbage[] = {0x00, 0x55, 0x13, 0xAA, 0xFF};
    for (uint8_t g : garbage) got |= parser.feed(g, 0);
    // sonra geçerli çerçeve
    for (size_t i = 0; i < n; ++i) got = parser.feed(buf[i], 0);
    TEST_ASSERT_TRUE(got);
    TEST_ASSERT_EQUAL_UINT8(MsgType::Aim, parser.frame().type);
}

void test_timeout_resets_parser() {
    uint8_t buf[64];
    const size_t n = buildAim(buf, sizeof(buf), 5.0f, 6.0f, 7.0f);

    // çerçevenin yarısını gönder
    for (size_t i = 0; i < n / 2; ++i) parser.feed(buf[i], 100);
    // 100ms üzeri sessizlik sonrası tam çerçeve → yine de parse edilmeli
    bool got = false;
    for (size_t i = 0; i < n; ++i) got = parser.feed(buf[i], 300);
    TEST_ASSERT_TRUE(got);
}

void test_oversize_len_rejected() {
    const uint8_t bad[] = {0x55, 0xAA, 0x01, 0xFF};  // len=255 > kMaxPayload
    bool got = false;
    for (uint8_t b : bad) got |= parser.feed(b, 0);
    TEST_ASSERT_FALSE(got);
    // parser resetlendi; geçerli çerçeve hâlâ işlenebilmeli
    uint8_t buf[64];
    const size_t n = buildAim(buf, sizeof(buf), 1.0f, 1.0f, 1.0f);
    for (size_t i = 0; i < n; ++i) got = parser.feed(buf[i], 0);
    TEST_ASSERT_TRUE(got);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_valid_aim_frame_parses);
    RUN_TEST(test_corrupt_crc_rejected);
    RUN_TEST(test_resync_after_garbage);
    RUN_TEST(test_timeout_resets_parser);
    RUN_TEST(test_oversize_len_rejected);
    return UNITY_END();
}
