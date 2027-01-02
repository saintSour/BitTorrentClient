#pragma once

#include "torrent_file.hpp"
#include "tracker.hpp"
#include "piece_manager.hpp"
#include "file_storage.hpp"

#include <boost/asio/awaitable.hpp>

#include <filesystem>
#include <queue>
#include <array>
#include <cstdint>
#include <functional>

namespace torrent {

class TorrentClient {
public:
    struct ProgressStats {
        size_t total_pieces = 0;
        size_t downloaded_pieces = 0;
        size_t total_bytes = 0;
        size_t downloaded_bytes = 0;
        size_t active_peers = 0;
        size_t known_peers = 0;
    };

    struct ClientConfig {
        std::filesystem::path torrent_path;
        std::filesystem::path output_dir = "./downloads";
        size_t max_peers = 30;
        uint16_t port = 6881;

        std::function<void(const ProgressStats&)> on_progress = nullptr;
    };


    explicit TorrentClient(ClientConfig config);

    ProgressStats stats() const;

    void run();

private:
    ProgressStats m_progress_stats;
    ClientConfig m_client_config;
    const TorrentFile m_t_file;
    const std::array<uint8_t, 20> m_peer_id;
    PieceManager m_pm;
    FileStorage m_f_storage;
    std::queue<Peer> m_peer_queue;
    bool m_is_running = false;

    boost::asio::awaitable<void> peer_worker();

    boost::asio::awaitable<void> run_client();

    boost::asio::awaitable<void> progress_loop();
};

} // namespace torrent