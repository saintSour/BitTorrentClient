#pragma once

#include "torrent_file.hpp"
#include "tracker.hpp"

#include <boost/asio.hpp>
#include <boost/asio/awaitable.hpp>

#include <vector>
#include <array>

namespace torrent
{
    
    class PeerSession {
    private:
        boost::asio::ip::tcp::socket socket;
        bool peer_choking = true;
        bool am_interested = false;
        std::vector<bool> bitfield;
        const TorrentFile& t_file;
        const std::array<uint8_t, 20>& peer_id;

    public:
        boost::asio::awaitable<void> connect_and_handshake(const Peer& peer);

        boost::asio::awaitable<void> read_message();

        boost::asio::awaitable<void> send_interested();

        boost::asio::awaitable<std::vector<uint8_t>> download_piece(size_t piece_index);

        bool has_piece(size_t index) const;

        static boost::asio::awaitable<PeerSession> connect();
    };

} // namespace torrent
