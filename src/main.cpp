// #include "bencode.hpp"
// #include "torrent_file.hpp"

// #include <boost/asio.hpp>

// #include <iostream>
// #include <fstream>

// int main(int argc, char** argv) {
//     try {
//         const auto tf = torrent::TorrentFile::load("../big-buck-bunny.torrent");

//         std::cout << "=== Torrent Metadata ===\n";
//         std::cout << "Name:         " << tf.name << "\n";
//         std::cout << "Announce:     " << tf.announce << "\n";
//         std::cout << "Info Hash:    " << tf.info_hash_hex() << "\n";
//         std::cout << "Total Size:   " << tf.total_length << " bytes (" 
//                   << std::fixed << std::setprecision(2) 
//                   << (static_cast<double>(tf.total_length) / (1024 * 1024)) << " MB)\n";
//         std::cout << "Piece Length: " << tf.piece_length << " bytes\n";
//         std::cout << "Pieces Count: " << tf.piece_hashes.size() << "\n";

//         std::cout << "\n=== Files (" << tf.files.size() << ") ===\n";
//         for (const auto& file : tf.files) {
//             std::cout << "  - " << file.path << " (" << file.length << " bytes)\n";
//         }

//         // Выведем первый хеш куска для проверки, что нарезка прошла успешно
//         if (!tf.piece_hashes.empty()) {
//             std::cout << "\nFirst piece hash (first 4 bytes): ";
//             for (size_t i = 0; i < 4; ++i) {
//                 std::cout << std::hex << std::setw(2) << std::setfill('0') 
//                           << static_cast<int>(tf.piece_hashes[0][i]);
//             }
//             std::cout << "...\n";
//         }

//     } catch (const std::exception& e) {
//         std::cerr << "Error: " << e.what() << "\n";
//         return 1;
//     }

//     return 0;
// }

#include "torrent_file.hpp"
#include "tracker.hpp"

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/io_context.hpp>

#include <array>
#include <cstring>
#include <exception>
#include <iostream>

int main() {
    try {
        const auto tf = torrent::TorrentFile::load("../big-buck-bunny.torrent");
        std::cout << "Loaded torrent: " << tf.name << "\n";
        std::cout << "Connecting to tracker: " << tf.announce << "...\n";

        // Формируем 20-байтный peer_id (формат Azureus-style: -MT0001- + 12 случайных символов)
        std::array<uint8_t, 20> peer_id{};
        const char* id_str = "-MT0001-123456789012";
        std::memcpy(peer_id.data(), id_str, 20);

        boost::asio::io_context ctx;

        boost::asio::co_spawn(
            ctx,
            torrent::get_peers(tf, peer_id),
            [](std::exception_ptr eptr, std::vector<torrent::Peer> peers) {
                try {
                    if (eptr) {
                        std::rethrow_exception(eptr);
                    }
                    std::cout << "Success! Peers received: " << peers.size() << "\n";
                    for (size_t i = 0; i < std::min<size_t>(peers.size(), 10); ++i) {
                        std::cout << "  - " << peers[i].ip << ":" << peers[i].port << "\n";
                    }
                } catch (const std::exception& e) {
                    std::cerr << "Tracker coroutine error: " << e.what() << "\n";
                }
            }
        );

        ctx.run();

    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
