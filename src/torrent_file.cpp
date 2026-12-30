#include "torrent_file.hpp"
#include "bencode.hpp"

#include <openssl/sha.h>

#include <fstream>
#include <stdexcept>
#include <sstream>
#include <cstring>
#include <unordered_set>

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

        std::unordered_set<std::string_view> seen_urls;
        auto add_tracker = [&seen_urls, &t_file](const std::string& url) -> bool {
            if (!url.empty() && seen_urls.insert(url).second) {
                t_file.announce_list.push_back(url);
                return true;
            }

            return false;
        };

        #pragma region 1
        const auto& root_dict = root.as<bencode::Dict>();
        if (auto it = root_dict.find("announce"); it != root_dict.end() && it->second.is<bencode::String>()) {
            t_file.announce = it->second.as<bencode::String>();
            add_tracker(t_file.announce);
        }

        if (auto it = root_dict.find("announce-list"); it != root_dict.end()) {
            for (const auto& outer : it->second.as<bencode::List>()) {
                for (const auto& inner : outer.as<bencode::List>()) {
                    add_tracker(inner.as<bencode::String>());
                }
            }
        }
        #pragma endregion

        if (t_file.announce_list.empty()) {
            throw std::runtime_error("No trackers found in torrent file");
        }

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
        auto piece_length = info_dict.at("piece length").as<bencode::Integer>();
        if (piece_length <= 0) {
            throw std::runtime_error("Invalid piece length");
        }
        t_file.piece_length = static_cast<uint64_t>(piece_length);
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
            auto total_length = it->second.as<bencode::Integer>();

            if (total_length <= 0) {
                throw std::runtime_error("Torrent file total length is corrupted");
            }

            t_file.total_length = total_length;
            t_file.files.push_back({ t_file.name, t_file.total_length});
        } else {
            if (auto files_it = info_dict.find("files"); files_it == info_dict.end()) {
                throw std::runtime_error("");//////////////////////////
            }

            for (const auto& file_value : info_dict.at("files").as<bencode::List>()) {
                const auto& file_dict = file_value.as<bencode::Dict>();
                auto length = file_dict.at("length").as<bencode::Integer>();
                if (length <= 0) {
                    throw std::runtime_error("Invalid file length");
                }
                t_file.total_length += static_cast<uint64_t>(length);

                fs::path abs_path = t_file.name;

                for (const auto& path_cut : file_dict.at("path").as<bencode::List>()) {
                    abs_path /= path_cut.as<bencode::String>();
                }
                

                t_file.files.push_back({abs_path.string(), static_cast<uint64_t>(length)});
            }
        }
        #pragma endregion

        if (t_file.total_length <= 0 || 
            (t_file.total_length + t_file.piece_length - 1) / t_file.piece_length != t_file.piece_hashes.size()) {
                throw std::runtime_error("Torrent empty or number of pieces is not correct");
            }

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