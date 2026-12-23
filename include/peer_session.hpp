#pragma once

#include "torrent_file.hpp"
#include "tracker.hpp"

#include <boost/asio.hpp>
#include <boost/asio/awaitable.hpp>

#include <vector>
#include <array>
#include <optional>

namespace torrent
{

    struct Block {
        uint32_t index;
        uint32_t begin;
        std::vector<uint8_t> data;
    };

    class PeerSession {
    private:
        boost::asio::ip::tcp::socket socket;
        bool peer_choking = true;
        bool am_interested = false;
        std::vector<bool> bitfield;
        const TorrentFile& t_file;
        const std::array<uint8_t, 20>& peer_id;

        explicit PeerSession(
            boost::asio::any_io_executor& exec,
            const TorrentFile& t_file,
            const std::array<uint8_t, 20>& peer_id
        ) : socket(exec), t_file(t_file), peer_id(peer_id) {}

        boost::asio::awaitable<void> connect_and_handshake(const Peer& peer);

        boost::asio::awaitable<std::optional<Block>> read_message();

        boost::asio::awaitable<void> prepare();

    public:
        boost::asio::awaitable<void> send_interested();

        boost::asio::awaitable<std::vector<uint8_t>> download_piece(size_t piece_index);

        bool has_piece(size_t index) const;

        static boost::asio::awaitable<PeerSession> connect(
            const TorrentFile& t_file,
            const std::array<uint8_t, 20>& peer_id,
            const Peer& peer
        );
    };

} // namespace torrent
