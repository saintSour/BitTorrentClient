#pragma once

#include <string>
#include <string_view>
#include <array>
#include <vector>
#include <cstdint>
#include <filesystem>

namespace torrent {

    struct FileEntry {
        std::string path;
        uint64_t length = 0;
    };

    struct TorrentFile {
        std::string announce;
        std::vector<std::string> announce_list;

        std::string name;
        uint64_t piece_length = 0;
        uint64_t total_length = 0;

        std::vector<FileEntry> files;

        std::array<uint8_t, 20> info_hash;
        std::vector<std::array<uint8_t, 20>> piece_hashes;

        static TorrentFile load(const std::filesystem::path& path);

        std::string info_hash_hex() const;
    };

} // namespace torrent