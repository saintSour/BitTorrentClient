#include "torrent_client.hpp"

#include "torrent_file.hpp"
#include "tracker.hpp"
#include "peer_session.hpp"
#include "piece_manager.hpp"
#include "file_storage.hpp"
#include "utils.hpp"

#include <boost/asio.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/experimental/parallel_group.hpp>

#include <iostream>


namespace torrent {

TorrentClient::TorrentClient(ClientConfig config) : 
    m_client_config(std::move(config)),
    m_t_file(TorrentFile::load(m_client_config.torrent_path)),
    m_peer_id(generate_rand_peer_id()),
    m_pm(m_t_file.piece_hashes.size()),
    m_f_storage(m_t_file, m_client_config.output_dir) {
    
    m_progress_stats.total_pieces = m_t_file.piece_hashes.size();
    m_progress_stats.total_bytes = m_t_file.total_length;
}

TorrentClient::ProgressStats TorrentClient::stats() const {
    return m_progress_stats;
}

void TorrentClient::run() {
    boost::asio::io_context ctx;
    auto future = boost::asio::co_spawn(ctx, run_client(), boost::asio::use_future);

    ctx.run();
    future.get();
}

boost::asio::awaitable<void> TorrentClient::peer_worker() {

    struct PeerGuard { //ONLY ASYNCRONOUS, NOT MULTITHREADED
        size_t& counter;
        
        explicit PeerGuard(size_t& c) : counter(c) {
            ++counter;
        }

        ~PeerGuard() {
            --counter;
        }
    };

    while (!m_pm.is_complete()) {
        try {
            if (m_peer_queue.empty()) {
                co_return;
            }

            Peer peer = m_peer_queue.front();
            m_peer_queue.pop();

            auto session = co_await torrent::PeerSession::connect(m_t_file, m_peer_id, peer);
            PeerGuard guard(m_progress_stats.active_peers);

            while(!m_pm.is_complete()) {
                auto piece_idx = m_pm.pick_piece(session);

                if (!piece_idx) {
                    break;
                }

                try {
                    auto data = co_await session.download_piece(*piece_idx);

                    m_f_storage.write_piece(*piece_idx, data);

                    m_pm.mark_downloaded(*piece_idx);
                    m_progress_stats.downloaded_pieces += 1;
                    m_progress_stats.downloaded_bytes += data.size();

                    //std::cout << "Downloaded piece #" << *piece_idx << " from " << peer.ip << '\n';

                } catch (const std::exception& inner_e) {
                    //std::cout << "Peer exception: IP: " << peer.ip << " " 
                    //    << inner_e.what() << std::endl;

                    m_pm.mark_failed(*piece_idx);
                    break;
                }
            }

        } catch (const std::exception& e) {
            //std::cout << "Exception: " << e.what() << std::endl;
        }
    }
}

boost::asio::awaitable<void> TorrentClient::run_client() {
    auto peers = co_await torrent::get_peers(m_t_file, m_peer_id);

    for (const auto& p : peers) {
        m_peer_queue.push(p);
    }
    m_progress_stats.known_peers = m_peer_queue.size();

    //std::cout << "Success! Peers received: " << m_peer_queue.size() << "\n";
    //for (size_t i = 0; i < std::min<size_t>(peers.size(), 10); ++i) {
        //std::cout << "  - " << peers[i].ip << ":" << peers[i].port << "\n";
    //}

    auto exec = co_await boost::asio::this_coro::executor;
    auto make_worker = [&]() {
        return boost::asio::co_spawn(
            exec,
            peer_worker(),
            boost::asio::deferred
        );
    };
    
    using WorkerTask = decltype(make_worker());
    std::vector<WorkerTask> tasks;

    const size_t workers_count = std::min(
        m_client_config.max_peers,
        m_peer_queue.size()
    );

    m_is_running = true;
    if (m_client_config.on_progress) {
        boost::asio::co_spawn(exec, progress_loop(), boost::asio::detached);
    }

    for (size_t i = 0; i < workers_count; ++i) {
        tasks.push_back(make_worker());
    }

    co_await boost::asio::experimental::make_parallel_group(
        std::move(tasks)
    ).async_wait(boost::asio::experimental::wait_for_all(), boost::asio::use_awaitable);

    //if (m_pm.is_complete()) {
    //    std::cout << "Downloaded" << std::endl;
    //} else {
    //    std::cout << "Not downloaded" << std::endl;
    //}

    m_is_running = false;
}

boost::asio::awaitable<void> TorrentClient::progress_loop() {
    auto exec = co_await boost::asio::this_coro::executor;
    boost::asio::steady_timer timer(exec);

    while (m_is_running && !m_pm.is_complete()) {
        if (m_client_config.on_progress) {
            m_client_config.on_progress(m_progress_stats);
        }

        timer.expires_after(std::chrono::milliseconds(500));

        auto [ec] = co_await timer.async_wait(
            boost::asio::as_tuple(boost::asio::use_awaitable)
        );

        if (ec) {
            break;
        }
    }

     if (m_client_config.on_progress) {
        m_client_config.on_progress(m_progress_stats);
    }
}

} // namespace torrent