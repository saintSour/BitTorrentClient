#include <gtest/gtest.h>
#include "bencode.hpp"
#include "utils.hpp"
#include <limits>
#include <string>

using namespace std::string_literals;

TEST(BencodeHardcoreTest, IntegersBoundariesAndNegatives) {
    EXPECT_EQ(bencode::decode("i0e").as<bencode::Integer>(), 0);
    EXPECT_EQ(bencode::decode("i-1e").as<bencode::Integer>(), -1);
    EXPECT_EQ(bencode::decode("i9223372036854775807e").as<bencode::Integer>(),
              std::numeric_limits<int64_t>::max());
    EXPECT_EQ(bencode::decode("i-9223372036854775808e").as<bencode::Integer>(),
              std::numeric_limits<int64_t>::min());
}

TEST(BencodeHardcoreTest, BinaryStringsWithNullBytes) {
    const std::string payload{'\x00', static_cast<char>(0xff), '\x00', 'e', 'd', 'i'};
    ASSERT_EQ(payload.size(), 6);
    const std::string raw = "6:" + payload;
    ASSERT_EQ(raw.size(), 8);

    auto val = bencode::decode(raw);
    ASSERT_TRUE(val.is<bencode::String>());
    EXPECT_EQ(val.as<bencode::String>().size(), 6);
    EXPECT_EQ(val.as<bencode::String>(), payload);
}

TEST(BencodeHardcoreTest, RawDataSlicePreservedForInfoDict) {
    std::string info_raw = "d6:lengthi1024e4:name4:test12:piece lengthi512e6:pieces20:12345678901234567890e";
    std::string full = "d8:announce15:http://test.org4:info" + info_raw + "e";

    auto root = bencode::decode(full);
    const auto& info_val = root.as<bencode::Dict>().at("info");
    EXPECT_EQ(info_val.raw_data, info_raw);
}

TEST(BencodeHardcoreTest, DeeplyNestedStructures) {
    std::string nested;
    for (int i = 0; i < 100; ++i) nested += "l";
    nested += "i777e";
    for (int i = 0; i < 100; ++i) nested += "e";

    auto val = bencode::decode(nested);
    const bencode::Value* cur = &val;
    for (int i = 0; i < 100; ++i) {
        ASSERT_TRUE(cur->is<bencode::List>());
        ASSERT_EQ(cur->as<bencode::List>().size(), 1);
        cur = &cur->as<bencode::List>()[0];
    }
    EXPECT_EQ(cur->as<bencode::Integer>(), 777);
}

TEST(BencodeHardcoreTest, MalformedInputsThrow) {
    const std::vector<std::string> bad_inputs = {
        "",
        "i",
        "ie",
        "i00e",
        "i012e",
        "i-0e",
        "i12a3e",
        "i99999999999999999999999999999e", // overflow int64
        "5:abc",                           // truncated string
        "-3:abc",                          // negative string length
        "05:abcde",                        // leading zero in string length
        "l4:spam",                         // unclosed list
        "d3:key",                          // dict without value
        "di42e3:vale",                     // non-string dict key
        "d3:key3:valeextra"                // trailing garbage (поймает баг, если не проверяется конец буфера!)
    };

    for (const auto& bad : bad_inputs) {
        EXPECT_THROW(bencode::decode(bad), std::runtime_error) << "Failed on input: " << bad;
    }
}

TEST(BencodeHardcoreTest, WrongTypeAccessThrowsDescriptiveError) {
    auto val = bencode::decode("i42e");
    EXPECT_THROW(val.as<bencode::String>(), std::runtime_error);
    EXPECT_THROW(val.as<bencode::List>(), std::runtime_error);
    EXPECT_THROW(val.as<bencode::Dict>(), std::runtime_error);
}

TEST(UtilsTest, BigEndianRoundTrip) {
    uint8_t buf[8]{};
    torrent::write_big_end<uint32_t>(buf, 0x12345678U);
    EXPECT_EQ(buf[0], 0x12);
    EXPECT_EQ(buf[3], 0x78);
    EXPECT_EQ(torrent::read_big_end<uint32_t>(buf), 0x12345678U);

    torrent::write_big_end<uint64_t>(buf, 0x0102030405060708ULL);
    EXPECT_EQ(torrent::read_big_end<uint64_t>(buf), 0x0102030405060708ULL);
}
