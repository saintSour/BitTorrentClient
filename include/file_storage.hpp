#pragma once

#include <torrent_file.hpp>

#include <span>
#include <stdexcept>
#include <cstdint>
#include <fstream>
#include <vector>
#include <filesystem>

namespace torrent {

    class FileStorage {
    private:
        struct OpenFile {
            std::fstream stream;
            uint64_t start_offset;
            uint64_t file_length;
        };

        std::vector<OpenFile> files;
        uint64_t piece_length;
        uint64_t total_length;
    
    public:
        FileStorage(const TorrentFile& t_file, const std::filesystem::path& dir);

        void write_piece(size_t piece_index, std::span<const uint8_t> data);
    };

} // namespace torrent