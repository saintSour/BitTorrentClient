#include "torrent_file.hpp"
#include "tracker.hpp"
#include "peer_session.hpp"
#include "piece_manager.hpp"
#include "file_storage.hpp"


#include <boost/asio.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/experimental/parallel_group.hpp>

#include <array>
#include <cstring>
#include <exception>
#include <iostream>

boost::asio::awaitable<void> peer_worker(
    torrent::Peer peer,
    const torrent::TorrentFile& t_file,
    const std::array<uint8_t, 20>& peer_id,
    torrent::PieceManager& pm,
    torrent::FileStorage& f_storage) {
    
    try {
        auto session = co_await torrent::PeerSession::connect(t_file, peer_id, peer);

        while(!pm.is_complete()) {
            auto piece_idx = pm.pick_piece(session);

            if (!piece_idx) {
                co_return;
            }

            try {
                auto data = co_await session.download_piece(*piece_idx);

                f_storage.write_piece(*piece_idx, data);

                pm.mark_downloaded(*piece_idx);
                std::cout << "Downloaded piece #" << *piece_idx << " from " << peer.ip << '\n';

            } catch (const std::exception& inner_e) {
                std::cout << "Peer exception: IP: " << peer.ip << " " 
                    << inner_e.what() << std::endl;

                pm.mark_failed(*piece_idx);
                co_return;
            }
        }

    } catch (const std::exception& e) {
        std::cout << "Exception: " << e.what() << std::endl;
    }
}

boost::asio::awaitable<void> run_client(
    const torrent::TorrentFile& t_file,
    const std::array<uint8_t, 20>& peer_id) {
    auto peers = co_await torrent::get_peers(t_file, peer_id);

    std::cout << "Success! Peers received: " << peers.size() << "\n";
    for (size_t i = 0; i < std::min<size_t>(peers.size(), 10); ++i) {
        std::cout << "  - " << peers[i].ip << ":" << peers[i].port << "\n";
    }

    torrent::PieceManager pm(t_file.piece_hashes.size());
    torrent::FileStorage f_storage(t_file, "./downloads");

    auto exec = co_await boost::asio::this_coro::executor;
    auto make_worker = [&](const torrent::Peer& peer) {
        return boost::asio::co_spawn(
            exec,
            peer_worker(peer, t_file, peer_id, pm, f_storage),
            boost::asio::deferred
        );
    };
    
    using WorkerTask = decltype(make_worker(std::declval<torrent::Peer>()));
    std::vector<WorkerTask> tasks;

    for (const auto& peer : peers) {
        tasks.push_back(make_worker(peer));
    }

    co_await boost::asio::experimental::make_parallel_group(
        std::move(tasks)
    ).async_wait(boost::asio::experimental::wait_for_all(), boost::asio::use_awaitable);

    if (pm.is_complete()) {
        std::cout << "Downloaded" << std::endl;
    } else {
        std::cout << "Not downloaded" << std::endl;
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
