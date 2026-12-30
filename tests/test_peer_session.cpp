#include <gtest/gtest.h>
#include "peer_session.hpp"
#include "piece_manager.hpp"
#include "utils.hpp"

#include <boost/asio.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_future.hpp>
#include <openssl/sha.h>
#include <numeric>

namespace asio = boost::asio;
using tcp = asio::ip::tcp;

namespace {

std::array<uint8_t, 20> calc_sha1(std::span<const uint8_t> data) {
    std::array<uint8_t, 20> hash{};
    SHA1(data.data(), data.size(), hash.data());
    return hash;
}

// Корутина локального mock-пира, отдающего 2 куска (второй кусок неполный)
asio::awaitable<void> run_mock_peer(
    tcp::acceptor& acceptor,
    std::array<uint8_t, 20> expected_info_hash,
    std::vector<std::vector<uint8_t>> pieces_data
) {
    auto sock = co_await acceptor.async_accept(asio::use_awaitable);

    // 1. Читаем handshake клиента (68 байт)
    std::array<uint8_t, 68> client_hs{};
    co_await asio::async_read(sock, asio::buffer(client_hs), asio::use_awaitable);

    // Проверяем info_hash клиента
    EXPECT_TRUE(std::equal(expected_info_hash.begin(), expected_info_hash.end(), client_hs.begin() + 28));

    // 2. Отправляем свой handshake
    std::array<uint8_t, 68> server_hs{};
    server_hs[0] = 19;
    std::memcpy(server_hs.data() + 1, "BitTorrent protocol", 19);
    std::copy(expected_info_hash.begin(), expected_info_hash.end(), server_hs.begin() + 28);
    std::fill(server_hs.begin() + 48, server_hs.end(), 'M');
    co_await asio::async_write(sock, asio::buffer(server_hs), asio::use_awaitable);

    // 3. Отправляем Bitfield (1 байт: биты 7 и 6 = 1 -> 0b11000000 = 0xC0, т.е. есть куски 0 и 1)
    uint8_t bf_msg[6] = {0, 0, 0, 2, 5, 0xC0};
    co_await asio::async_write(sock, asio::buffer(bf_msg), asio::use_awaitable);

    // 4. Читаем Interested от клиента (5 байт)
    uint8_t interested[5]{};
    co_await asio::async_read(sock, asio::buffer(interested), asio::use_awaitable);
    EXPECT_EQ(interested[4], 2);

    // 5. Отправляем Unchoke (ID = 1)
    uint8_t unchoke[5] = {0, 0, 0, 1, 1};
    co_await asio::async_write(sock, asio::buffer(unchoke), asio::use_awaitable);

    // 6. Обслуживаем запросы Request (ID = 6), пока клиент не закроет соединение
    boost::system::error_code ec;
    while (true) {
        uint8_t len_buf[4]{};
        co_await asio::async_read(sock, asio::buffer(len_buf), asio::redirect_error(asio::use_awaitable, ec));
        if (ec) break;

        uint32_t msg_len = torrent::read_big_end<uint32_t>(len_buf);
        std::vector<uint8_t> payload(msg_len);
        co_await asio::async_read(sock, asio::buffer(payload), asio::redirect_error(asio::use_awaitable, ec));
        if (ec) break;

        if (payload[0] == 6 && payload.size() == 13) { // Request
            uint32_t idx = torrent::read_big_end<uint32_t>(payload.data() + 1);
            uint32_t begin = torrent::read_big_end<uint32_t>(payload.data() + 5);
            uint32_t req_len = torrent::read_big_end<uint32_t>(payload.data() + 9);

            const auto& piece = pieces_data.at(idx);
            std::vector<uint8_t> resp(4 + 9 + req_len);
            torrent::write_big_end<uint32_t>(resp.data(), 9 + req_len);
            resp[4] = 7; // Piece message ID
            torrent::write_big_end<uint32_t>(resp.data() + 5, idx);
            torrent::write_big_end<uint32_t>(resp.data() + 9, begin);
            std::memcpy(resp.data() + 13, piece.data() + begin, req_len);

            co_await asio::async_write(sock, asio::buffer(resp), asio::use_awaitable);
        }
    }
}

} // namespace

TEST(PeerSessionIntegrationTest, DownloadsAndVerifiesMultiplePiecesOverLocalTcp) {
    asio::io_context ioc;

    // Готовим 2 куска: кусок 0 = 40000 байт (больше 2 блоков по 16 КБ!), кусок 1 = 10000 байт
    std::vector<uint8_t> p0(40000);
    std::vector<uint8_t> p1(10000);
    std::iota(p0.begin(), p0.end(), uint8_t{1});
    std::iota(p1.begin(), p1.end(), uint8_t{99});

    torrent::TorrentFile tf;
    tf.name = "mock.bin";
    tf.piece_length = 40000;
    tf.total_length = 50000;
    tf.info_hash.fill(0x42);
    tf.piece_hashes = { calc_sha1(p0), calc_sha1(p1) };

    std::array<uint8_t, 20> my_peer_id{};
    my_peer_id.fill('T');

    tcp::acceptor acceptor(ioc, tcp::endpoint(asio::ip::address_v4::loopback(), 0));
    uint16_t port = acceptor.local_endpoint().port();

    asio::co_spawn(ioc, run_mock_peer(acceptor, tf.info_hash, {p0, p1}), asio::detached);

    auto client_fut = asio::co_spawn(ioc, [&]() -> asio::awaitable<void> {
        torrent::Peer peer{"127.0.0.1", port};
        auto session = co_await torrent::PeerSession::connect(tf, my_peer_id, peer);

        EXPECT_TRUE(session.has_piece(0));
        EXPECT_TRUE(session.has_piece(1));
        EXPECT_THROW(session.has_piece(2), std::out_of_range);

        torrent::PieceManager pm(2);
        while (!pm.is_complete()) {
            auto idx = pm.pick_piece(session);
            EXPECT_TRUE(idx.has_value());
            auto data = co_await session.download_piece(*idx);
            if (*idx == 0) EXPECT_EQ(data, p0);
            if (*idx == 1) EXPECT_EQ(data, p1);
            pm.mark_downloaded(*idx);
        }
        EXPECT_TRUE(pm.is_complete());
    }, asio::use_future);

    ioc.run();
    EXPECT_NO_THROW(client_fut.get());
}

TEST(PeerSessionIntegrationTest, RejectsCorruptedPieceData) {
    asio::io_context ioc;

    std::vector<uint8_t> p0(16384, 0xAA);
    torrent::TorrentFile tf;
    tf.piece_length = 16384;
    tf.total_length = 16384;
    tf.info_hash.fill(0x11);
    tf.piece_hashes = { calc_sha1(p0) };

    // Сервер отдаст испорченные байты (0xBB вместо 0xAA)
    std::vector<uint8_t> corrupted_p0(16384, 0xBB);

    std::array<uint8_t, 20> my_peer_id{};
    tcp::acceptor acceptor(ioc, tcp::endpoint(asio::ip::address_v4::loopback(), 0));
    uint16_t port = acceptor.local_endpoint().port();

    asio::co_spawn(ioc, run_mock_peer(acceptor, tf.info_hash, {corrupted_p0}), asio::detached);

    auto client_fut = asio::co_spawn(ioc, [&]() -> asio::awaitable<void> {
        auto session = co_await torrent::PeerSession::connect(tf, my_peer_id, {"127.0.0.1", port});
        co_await session.download_piece(0);
    }, asio::use_future);

    ioc.run();
    EXPECT_THROW(client_fut.get(), std::runtime_error);
}
