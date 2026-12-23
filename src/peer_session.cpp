#include "peer_session.hpp"
#include "utils.hpp"

#include <boost/asio/experimental/awaitable_operators.hpp>

#include <chrono>

namespace torrent
{
    namespace asio = boost::asio;
    using namespace std::chrono_literals;
    using namespace asio::experimental::awaitable_operators;

    template <typename T>
    asio::awaitable<T> run_with_timeout(asio::awaitable<T> awaitable, std::chrono::seconds timeout) {
        auto exec = co_await asio::this_coro::executor;
        asio::steady_timer timer(exec, timeout);

        auto res = co_await (std::move(awaitable) || timer.async_wait(asio::use_awaitable));

        if (res.index() == 1) {
            throw std::runtime_error("Peer operation timeout");
        }

        if constexpr (std::is_void_v<T>) {
            co_return;
        } else {
            co_return std::get<0>(res);
        }
    }

    asio::awaitable<void> PeerSession::connect_and_handshake(const Peer& peer) {
        asio::ip::tcp::endpoint endpoint(asio::ip::make_address(peer.ip), peer.port);

        co_await run_with_timeout(
            socket.async_connect(endpoint, asio::use_awaitable),
            5s
        );

        std::array<uint8_t, 68> req{};

        constexpr std::string_view pstr = "BitTorrent protocol";
        
        req[0] = 0x13;
        std::memcpy(req.data() + 1, pstr.data(), pstr.size());
        std::memcpy(req.data() + 28, t_file.info_hash.data(), t_file.info_hash.size());
        std::memcpy(req.data() + 48, peer_id.data(), peer_id.size());
        
        co_await run_with_timeout(
            asio::async_write(socket, asio::buffer(req), asio::use_awaitable),
            5s
        );

        std::array<uint8_t, 68> resp{};

        co_await run_with_timeout(
            asio::async_read(socket, asio::buffer(resp), asio::use_awaitable),
            5s
        );

        if (resp[0] != 0x13 ||
            std::memcmp(pstr.data(), resp.data() + 1, pstr.size()) != 0 ||
            std::memcmp(resp.data() + 28, t_file.info_hash.data(), 20) != 0) {
            throw std::runtime_error("Peer info_hash mismatch");
        }

        bitfield.assign(t_file.piece_hashes.size(), false);
    }

    asio::awaitable<void> PeerSession::read_message() {
        std::array<uint8_t, 4> length_buf{};
        co_await run_with_timeout(
            asio::async_read(socket, asio::buffer(length_buf), asio::use_awaitable),
            15s
        );

        uint32_t length = read_big_end<uint32_t>(length_buf.data());

        if (length > 1024 * 1024) {
            throw std::runtime_error("Frame length is too big");
        }

        // Keep Alive
        if (length == 0) {
            co_return;
        }

        std::vector<uint8_t> data(length, 0);

        co_await run_with_timeout(
            asio::async_read(socket, asio::buffer(data), asio::use_awaitable),
            15s
        );

        // Message ID
        uint8_t ID = data[0];

        switch (ID)
        {
        // Peer Choking
        case 0:
            peer_choking = true;
            break;
        case 1:
            peer_choking = false;
            break;
        // Have
        case 4: {
            if (data.size() != 5) {
                throw std::runtime_error("Data size is not 5 bytes");
            }
            uint32_t piece_index = read_big_end<uint32_t>(data.data() + 1);
            if (piece_index >= bitfield.size()) {
                throw std::runtime_error("Piece index out of range");
            }
            bitfield[piece_index] = true;
            break;
        }
        // Bitfield
        case 5: {
            size_t expected_bytes = (bitfield.size() + 7) / 8;
            if (data.size() - 1 != expected_bytes) {
                throw std::runtime_error("Invalid bitfield length");
            }

            for (size_t i = 0; i < bitfield.size(); i++) {
                size_t byte_idx = 1 + (i / 8);
                uint8_t bit_offset = 7 - (i % 8);
                bitfield[i] = ((data[byte_idx] >> bit_offset) & 1) != 0;
            }

            // Checking tail bits (Must be zero)
            for (size_t i = bitfield.size(); i < expected_bytes * 8; ++i) {
                size_t byte_idx = 1 + (i / 8);
                uint8_t bit_offset = 7 - (i % 8);
                if (((data[byte_idx] >> bit_offset) & 1) != 0) {
                    throw std::runtime_error("Non-zero tail bits in bitfield");
                }
            }
            

            break;
        }
            
        default:
            co_return;
            //throw std::runtime_error("Incorrect message ID");
        }
    }

    asio::awaitable<void> PeerSession::send_interested() {
        std::array<uint8_t, 5> message{};
        write_big_end(message.data(), uint32_t{1});
        message[4] = 2;

        co_await run_with_timeout(
            asio::async_write(socket, asio::buffer(message), asio::use_awaitable),
            5s
        );
        am_interested = true;
    }

    asio::awaitable<std::vector<uint8_t>> PeerSession::download_piece(size_t piece_index) {
        size_t piece_size = std::min(t_file.piece_length, t_file.total_length - piece_index * t_file.piece_length);
    }

    bool PeerSession::has_piece(size_t index) const {

    }

    asio::awaitable<PeerSession> PeerSession::connect() {

    }

} // namespace torrent