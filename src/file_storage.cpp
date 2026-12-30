#include "file_storage.hpp"

namespace torrent {
    namespace fs = std::filesystem;

    FileStorage::FileStorage(const TorrentFile& t_file, const fs::path& dir) {
        total_length = t_file.total_length;
        piece_length = t_file.piece_length;

        uint64_t current_offset = 0;
        for (const auto& file : t_file.files) {
            fs::path file_path = dir / file.path;

            if (file_path.has_parent_path()) {
                fs::create_directories(file_path.parent_path());
            }
            
            if (!fs::exists(file_path)) {
                std::ofstream create_file(file_path, std::ios::binary);
            }

            std::fstream stream(file_path, std::ios::binary | std::ios::in | std::ios::out);

            if (!stream.is_open()) {
                throw std::runtime_error("Failed to open file: " + file_path.string());
            }

            files.push_back({ std::move(stream), current_offset, file.length });
            current_offset += file.length;
        }
    }

    void FileStorage::write_piece(size_t piece_index, std::span<const uint8_t> data) {
        uint64_t piece_start = piece_index * piece_length;
        uint64_t piece_end = piece_start + data.size();

        if (piece_end > total_length) {
            throw std::out_of_range("Piece end is out of total file length");
        }

        for (auto& file : files) {
            uint64_t file_end = file.start_offset + file.file_length;
            if (file_end <= piece_start) {
                continue;
            }

            if (file.start_offset >= piece_end) {
                break;
            }

            // NeuroCode
            uint64_t overlap_start = std::max(piece_start, file.start_offset);
            uint64_t overlap_end = std::min(piece_end, file_end);
            uint64_t bytes_to_write = overlap_end - overlap_start;
            uint64_t file_offset = overlap_start - file.start_offset;
            size_t buf_offset = overlap_start - piece_start;
            // NeuroCode

            file.stream.seekp(static_cast<std::streamoff>(file_offset));
            file.stream.write(
                reinterpret_cast<const char*>(data.data() + buf_offset),
                static_cast<std::streamsize>(bytes_to_write)
            );
            file.stream.flush();

            if (!file.stream) {
                throw std::runtime_error("Failed to write piece to disk");
            }
        }
    }

} // namespace torrent