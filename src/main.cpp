#include "torrent_file.hpp"
#include "tracker.hpp"
#include "peer_session.hpp"

#include <boost/asio.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/awaitable.hpp>

#include <array>
#include <cstring>
#include <exception>
#include <iostream>

boost::asio::awaitable<void> run_client(
    const torrent::TorrentFile& t_file,
    const std::array<uint8_t, 20>& peer_id) {
    auto peers = co_await torrent::get_peers(t_file, peer_id);

    std::cout << "Success! Peers received: " << peers.size() << "\n";
    for (size_t i = 0; i < std::min<size_t>(peers.size(), 10); ++i) {
        std::cout << "  - " << peers[i].ip << ":" << peers[i].port << "\n";
    }
    
    for (const auto& peer : peers) {
        try {
            auto session = co_await torrent::PeerSession::connect(t_file, peer_id, peer);
            auto piece_data = co_await session.download_piece(0);

            std::cout << "Done: \t IP: " << peer.ip << " Size: " << piece_data.size();
            break;

        } catch (const std::exception& e) {
            std::cout << "Exception: " << e.what() << std::endl;
        }
    }
}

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
            run_client(tf, peer_id),
            [](std::exception_ptr eptr) {
                try {
                    if (eptr) {
                        std::rethrow_exception(eptr);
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
