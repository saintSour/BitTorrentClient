#include "tracker.hpp"

#include <concepts>
#include <random>
#include <boost/asio/experimental/awaitable_operators.hpp>
#include <boost/asio/experimental/parallel_group.hpp>
#include <iostream>
#include <chrono>

namespace asio = boost::asio;
using namespace std::chrono_literals;

namespace torrent {

    namespace {

        template <std::unsigned_integral T>
        void write_big_end(uint8_t* ptr, T n) {
            for (size_t i = 0; i < sizeof(T); i++) {
                auto shift = (sizeof(T) - 1 - i) * 8;
                ptr[i] = static_cast<uint8_t>((n >> shift) & 0xFF);
            }
        }

        template <std::unsigned_integral T>
        T read_big_end(const uint8_t* ptr) {
            T result = 0;
            for (size_t i = 0; i < sizeof(T); i++) {
                auto shift = (sizeof(T) - 1 - i) * 8;
                result |= static_cast<T>(ptr[i]) << shift;
            }
            return result;
        }

        uint32_t trans_id_gen() {
            thread_local std::random_device rd;
            thread_local std::mt19937 mersenne(rd());

            std::uniform_int_distribution<uint32_t> d(0, UINT32_MAX);
            return d(mersenne);
        }

        std::pair<std::string, uint16_t> url_parse(std::string_view url) {
            if (!url.starts_with("udp://")) {
                throw std::runtime_error("URL does not contain UDP prefix");
            }

            url.remove_prefix(6);

            if (size_t sl_pos = url.find('/'); sl_pos != std::string_view::npos) {
                url.remove_suffix(url.size() - sl_pos);
            }

            size_t c_pos = url.find(':');

            if (c_pos == std::string_view::npos) {
                throw std::runtime_error("URL does not contain colon symbol");
            }
            std::string host(url.substr(0, c_pos));
            std::string_view port_sv = url.substr(c_pos + 1);

            if (host.empty() || port_sv.empty()) {
                throw std::runtime_error("URL does not contain port or host");
            }

            uint16_t port = 0;
            auto [ptr, ec] = std::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), port);
            if (ec != std::errc{} || ptr != port_sv.data() + port_sv.size() || port == 0) {
                throw std::runtime_error("URL does not contain valid port");
            }

            return { host, port };
        }

        asio::awaitable<size_t> recv_with_timeout(
            asio::ip::udp::socket& socket, 
            asio::mutable_buffer buf, 
            std::chrono::seconds timeout
        ) {
            using namespace asio::experimental::awaitable_operators;
            asio::steady_timer timer(co_await asio::this_coro::executor, timeout);
            asio::ip::udp::endpoint sender_ep;

            auto res = co_await (socket.async_receive_from(
                buf,
                sender_ep,
                asio::as_tuple(asio::use_awaitable)
            ) || timer.async_wait(asio::as_tuple(asio::use_awaitable)));

            if (res.index() == 1) {
                throw std::runtime_error("Tracker timeout");
            }

            auto [ec, bytes] = std::get<0>(res);
            if (ec) {
                throw std::runtime_error("Failed to receive packet " + ec.what());
            }

            co_return bytes;
        }

        boost::asio::awaitable<std::vector<Peer>> query_udp_tracker(
            std::string_view url, 
            const TorrentFile& t_file, 
            const std::array<uint8_t, 20>& peer_id
        ) {
            auto exec = co_await asio::this_coro::executor;
            asio::ip::udp::socket socket(exec);

            asio::ip::udp::resolver rsvl(exec);

            auto [host, port] = url_parse(url);

            auto [ec, end_p] = co_await rsvl.async_resolve(host, std::to_string(port), asio::as_tuple(asio::use_awaitable));
            
            if (ec || end_p.empty()) {
                throw std::runtime_error("DNS resolving failure");
            }

            auto endpoint = end_p.begin()->endpoint();
            socket.open(endpoint.protocol(), ec);

            if (ec) {
                throw std::runtime_error("Failed to open socket");
            }

            #pragma region networking
            std::array<uint8_t, 16> connect_req{};
            uint32_t tx_id = trans_id_gen();

            write_big_end(connect_req.data(), uint64_t{0x41727101980});
            write_big_end(connect_req.data() + 8, uint32_t{0x0});
            write_big_end(connect_req.data() + 12, tx_id);

            auto [sendcon_ec, sendcon_bytes] = co_await socket.async_send_to(
                asio::buffer(connect_req),
                endpoint,
                asio::as_tuple(asio::use_awaitable)
            );

            if (sendcon_ec) {
                throw std::runtime_error("Failed to send connection request");
            }

            std::array<uint8_t, 1024> recv_buf{};
            asio::ip::udp::endpoint sender_ep;

            size_t recvconn_bytes = co_await recv_with_timeout(socket, asio::buffer(recv_buf), 3s);

            if (recvconn_bytes < 16) {
                throw std::runtime_error("Failed to receive connection answer");
            }

            uint32_t action = read_big_end<uint32_t>(recv_buf.data());
            uint32_t resp_tx_id = read_big_end<uint32_t>(recv_buf.data() + 4);
            uint64_t connection_id = read_big_end<uint64_t>(recv_buf.data() + 8);

            if (action != 0 || resp_tx_id != tx_id) {
                throw std::runtime_error("action != 0 || resp_tx_id != tx_id");
            }
            std::cout << connection_id << '\n';///////////////////////


            std::array<uint8_t, 98> announce_req{};

            #pragma region announe_req_forming
            write_big_end(announce_req.data(), connection_id);
            write_big_end(announce_req.data() + 8, uint32_t{0x1});
            uint32_t ann_tx_id = trans_id_gen();
            write_big_end(announce_req.data() + 12, ann_tx_id);
            std::memcpy(announce_req.data() + 16, t_file.info_hash.data(), 20);
            std::memcpy(announce_req.data() + 36, peer_id.data(), 20);
            write_big_end(announce_req.data() + 56, uint64_t{0x0});
            write_big_end(announce_req.data() + 64, static_cast<uint64_t>(t_file.total_length));
            write_big_end(announce_req.data() + 72, uint64_t{0x0});
            write_big_end(announce_req.data() + 80, uint32_t{0x2});
            write_big_end(announce_req.data() + 84, uint32_t{0x0});
            write_big_end(announce_req.data() + 88, trans_id_gen());
            write_big_end(announce_req.data() + 92, uint32_t{0xFFFFFFFF});
            write_big_end(announce_req.data() + 96, uint16_t{6881});
            #pragma endregion

            auto [sendann_ec, sendann_bytes] = co_await socket.async_send_to(
                asio::buffer(announce_req),
                endpoint,
                asio::as_tuple(asio::use_awaitable)
            );

            if (sendann_ec) {
                throw std::runtime_error("Failed to send announce request");
            }

            size_t recvann_bytes = co_await recv_with_timeout(socket, asio::buffer(recv_buf), 3s);

            if (recvann_bytes < 20 ) {
                throw std::runtime_error("Failed to receive announce answer");
            }

            uint32_t ann_action = read_big_end<uint32_t>(recv_buf.data());
            uint32_t ann_resp_tx_id = read_big_end<uint32_t>(recv_buf.data() + 4);
            //uint64_t ann_connection_id = read_big_end<uint64_t>(recv_buf.data() + 8);
            if (ann_action != 1 || ann_resp_tx_id != ann_tx_id) {
                throw std::runtime_error("ann_action != 1 || ann_resp_tx_id != ann_tx_id");
            }

            std::vector<Peer> peers{};
            for(size_t off = 20; off + 6 <= recvann_bytes; off += 6) {
                uint32_t ip = read_big_end<uint32_t>(recv_buf.data() + off);
                uint16_t port = read_big_end<uint16_t>(recv_buf.data() + 4 + off);

                peers.push_back({ asio::ip::address_v4(ip).to_string(), port });
            }
            #pragma endregion

            co_return peers;
        }

    } // namespace

    boost::asio::awaitable<std::vector<Peer>> get_peers(
        const TorrentFile& t_file,
        const std::array<uint8_t, 20>& peer_id
    ) {
        auto exec = co_await asio::this_coro::executor;

        auto make_task = [exec, &t_file, &peer_id](const std::string& url) { 
            return asio::co_spawn(exec, query_udp_tracker(url, t_file, peer_id), asio::deferred); 
        };

        using TaskType = decltype(make_task(std::declval<std::string>()));
        std::vector<TaskType> tasks;

        std::vector<Peer> all_peers{};
        std::vector<std::string_view> active_urls;

        for (const auto& ann : t_file.announce_list) {
            if (!ann.starts_with("udp://")) {
                continue;
            }

            active_urls.push_back(ann);

            auto task = make_task(ann);
            tasks.push_back(std::move(task));
        }

        if (tasks.empty()) {
            co_return std::vector<Peer>{};
        }

        auto par_trackers = asio::experimental::make_parallel_group(std::move(tasks));

        auto [order, exceptions, results] = co_await par_trackers.async_wait(
            asio::experimental::wait_for_all(),
            asio::use_awaitable
        );

        for (size_t i = 0; i < results.size(); ++i) {
            try {
                if (exceptions[i]) {
                    //Maybe rethrow exception?
                    std::rethrow_exception(exceptions[i]);
                }

                all_peers.insert(all_peers.end(), results[i].begin(), results[i].end());
            } catch (const std::exception& ex) {
                std::cout << active_urls[i] << ": " << ex.what() << std::endl;
            } catch (...) {
                std::cout << "UNDEFINED EXCEPTION" << std::endl;
            }
        }

//////////////////////////////////////////////////////////////
        std::ranges::sort(all_peers);
        auto [first, last] = std::ranges::unique(all_peers); 
        all_peers.erase(first, last);
//////////////////////////////////////////////////////////////
        co_return all_peers;
    }
    
} // namespace torrent