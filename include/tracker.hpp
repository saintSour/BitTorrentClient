#pragma once

#include "torrent_file.hpp"

#include <boost/asio.hpp>
#include <boost/asio/awaitable.hpp>

#include <string>
#include <cstdint>
#include <vector>

namespace torrent {

    struct Peer {
        std::string ip;
        uint16_t port;

        auto operator<=>(const Peer&) const = default;
        //boost::asio::ip::tcp::endpoint
    };

    boost::asio::awaitable<std::vector<Peer>> get_peers(
        const TorrentFile& t_file,
        const std::array<uint8_t, 20>& peer_id
    );
    
} // namespace torrent