#include "torrent_file.hpp"
#include "bencode.hpp"

#include <openssl/sha.h>

#include <fstream>
#include <stdexcept>
#include <sstream>
#include <cstring>

namespace torrent {

    namespace fs = std::filesystem;

    TorrentFile TorrentFile::load(const fs::path& path) {
        std::ifstream file(path, std::ios::binary);

        if (!file.is_open()) {
            throw std::runtime_error("");//////////////////////////
        }

        std::ostringstream ss;
        ss << file.rdbuf();
        std::string file_content = ss.str();

        TorrentFile t_file;
        auto root = bencode::decode(file_content);

        #pragma region 1
        const auto& root_dict = root.as<bencode::Dict>();
        t_file.announce = root_dict.at("announce").as<bencode::String>();
        t_file.announce_list.push_back(t_file.announce);

        if (auto it = root_dict.find("announce-list"); it != root_dict.end()) {
            for (const auto& outer : it->second.as<bencode::List>()) {
                for (const auto& inner : outer.as<bencode::List>()) {
                    t_file.announce_list.push_back(inner.as<bencode::String>());
                }
            }
        }
        #pragma endregion

        #pragma region 2
        const auto& info_val = root_dict.at("info");
        SHA1(
            reinterpret_cast<const unsigned char*>(info_val.raw_data.data()),
            info_val.raw_data.size(),
            t_file.info_hash.data()
        );
        #pragma endregion

        #pragma region 3
        const auto& info_dict = info_val.as<bencode::Dict>();
        t_file.name = info_dict.at("name").as<bencode::String>();
        t_file.piece_length = info_dict.at("piece length").as<bencode::Integer>();
        #pragma endregion

        #pragma region 4
        const auto& pieces_str = info_dict.at("pieces").as<bencode::String>();
        if (pieces_str.size() % 20 != 0) {
            throw std::runtime_error("");//////////////////////////
        }
        size_t count = pieces_str.size() / 20;
        t_file.piece_hashes.resize(count);
        for (size_t i = 0; i < count; i++) {
            std::memcpy(t_file.piece_hashes[i].data(), pieces_str.data() + i * 20, 20);
        }
        
        #pragma endregion

        #pragma region 5
        if (auto it = info_dict.find("length"); it != info_dict.end()) {
            t_file.total_length = it->second.as<bencode::Integer>();
            t_file.files.push_back({ t_file.name, t_file.total_length});
        } else {
            if (auto files_it = info_dict.find("files"); files_it == info_dict.end()) {
                throw std::runtime_error("");//////////////////////////
            }

            for (const auto& file_value : info_dict.at("files").as<bencode::List>()) {
                const auto& file_dict = file_value.as<bencode::Dict>();
                int64_t length = file_dict.at("length").as<bencode::Integer>();
                t_file.total_length += length;

                fs::path abs_path = t_file.name;

                for (const auto& path_cut : file_dict.at("path").as<bencode::List>()) {
                    abs_path /= path_cut.as<bencode::String>();
                }
                

                t_file.files.push_back({abs_path.string(), length});
            }
        }
        #pragma endregion

        return t_file;
    }

    std::string TorrentFile::info_hash_hex() const {
        auto byte_to_hex = [](uint8_t byte) -> std::string {
            constexpr char hex_chars[] = "0123456789ABCDEF";
            return { hex_chars[byte >> 4], hex_chars[byte & 0x0F] };
        };

        std::string result;
        result.reserve(40);

        for (const auto byte : info_hash) {
            result += byte_to_hex(byte);
        }
        
        return result;
    }

} // namespace torrent