#include <gtest/gtest.h>
#include "torrent_file.hpp"
#include "file_storage.hpp"
#include <filesystem>
#include <fstream>
#include <numeric>
#include <random>

namespace fs = std::filesystem;

class StorageFixture : public ::testing::Test {
protected:
    fs::path temp_dir;

    void SetUp() override {
        temp_dir = fs::temp_directory_path() / ("mytorrent_test_" + std::to_string(std::random_device{}()));
        fs::create_directories(temp_dir);
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(temp_dir, ec);
    }

    fs::path write_temp_torrent(const std::string& content) {
        auto p = temp_dir / "test.torrent";
        std::ofstream out(p, std::ios::binary);
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        return p;
    }

    std::vector<uint8_t> read_file_bytes(const fs::path& p) {
        std::ifstream in(p, std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
    }
};

TEST_F(StorageFixture, SingleFileTorrentLoadAndInfoHash) {
    // Собираем валидный bencode-торрент в памяти
    std::string pieces(40, 'A'); // 2 куска по 20 байт хеша
    std::string raw =
        "d8:announce20:http://tracker.local13:announce-listll20:http://tracker.localel17:http://tracker.eeee"
        "4:infod6:lengthi1500e4:name9:video.mp412:piece lengthi1024e6:pieces40:" + pieces + "ee";

    auto tf = torrent::TorrentFile::load(write_temp_torrent(raw));

    EXPECT_EQ(tf.announce, "http://tracker.local");
    EXPECT_EQ(tf.name, "video.mp4");
    EXPECT_EQ(tf.piece_length, 1024);
    EXPECT_EQ(tf.total_length, 1500);
    ASSERT_EQ(tf.files.size(), 1);
    EXPECT_EQ(tf.files[0].path, "video.mp4");
    EXPECT_EQ(tf.piece_hashes.size(), 2);
    EXPECT_EQ(tf.info_hash_hex().size(), 40);
}

TEST_F(StorageFixture, MultiFileWriteAcrossFileBoundariesAndOutOfOrder) {
    // 3 файла: 300 байт, 500 байт, 700 байт (итого 1500 байт)
    // piece_length = 1000 ->
    //   Кусок 0 (1000 байт) задевает: весь файл 1 (300), весь файл 2 (500) и первые 200 байт файла 3!
    //   Кусок 1 (500 байт, укороченный последний) пишет оставшиеся 500 байт в файл 3!
    std::string pieces(40, 'B');
    std::string raw =
        "d8:announce20:http://tracker.local"
        "4:infod5:filesl"
        "d6:lengthi300e4:pathl9:part1.txtee"
        "d6:lengthi500e4:pathl6:subdir9:part2.txtee"
        "d6:lengthi700e4:pathl6:subdir4:deep9:part3.txtee"
        "e4:name8:root_dir12:piece lengthi1000e6:pieces40:" + pieces + "ee";

    auto tf = torrent::TorrentFile::load(write_temp_torrent(raw));
    ASSERT_EQ(tf.total_length, 1500);

    fs::path out_dir = temp_dir / "downloads";
    torrent::FileStorage storage(tf, out_dir);

    // Генерируем эталонный массив на 1500 байт с уникальным паттерном
    std::vector<uint8_t> expected(1500);
    for (size_t i = 0; i < expected.size(); ++i) {
        expected[i] = static_cast<uint8_t>((i * 31 + 17) & 0xFF);
    }

    // Пишем куски В ОБРАТНОМ ПОРЯДКЕ (сначала кусок 1, потом кусок 0)
    storage.write_piece(1, std::span<const uint8_t>(expected.data() + 1000, 500));
    storage.write_piece(0, std::span<const uint8_t>(expected.data(), 1000));

    auto f1 = read_file_bytes(out_dir / "root_dir" / "part1.txt");
    auto f2 = read_file_bytes(out_dir / "root_dir" / "subdir" / "part2.txt");
    auto f3 = read_file_bytes(out_dir / "root_dir" / "subdir" / "deep" / "part3.txt");

    ASSERT_EQ(f1.size(), 300);
    ASSERT_EQ(f2.size(), 500);
    ASSERT_EQ(f3.size(), 700);

    std::vector<uint8_t> combined;
    combined.insert(combined.end(), f1.begin(), f1.end());
    combined.insert(combined.end(), f2.begin(), f2.end());
    combined.insert(combined.end(), f3.begin(), f3.end());

    EXPECT_EQ(combined, expected);
}

TEST_F(StorageFixture, CorruptedPieceHashCountThrows) {
    // Размер 1500, piece_length 1000 -> нужно 2 хеша (40 байт), даём только 1 (20 байт)
    std::string pieces(20, 'C');
    std::string raw =
        "d8:announce21:http://tracker.local"
        "4:infod6:lengthi1500e4:name4:test12:piece lengthi1000e6:pieces20:" + pieces + "ee";

    EXPECT_THROW(torrent::TorrentFile::load(write_temp_torrent(raw)), std::runtime_error);
}
