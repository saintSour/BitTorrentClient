#pragma once

#include <concepts>
#include <random>
#include <cstring>

namespace torrent {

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

    inline std::array<uint8_t, 20> generate_rand_peer_id() {
        static constexpr std::string_view charset = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        static thread_local std::mt19937 rng{std::random_device{}()};
        std::uniform_int_distribution<size_t> dist(0, charset.size() - 1);

        std::array<uint8_t, 20> result{};

        std::memcpy(result.data(), "-MT0001-", 8);

        std::generate_n(result.begin() + 8, 12,
            [&]() {
                return static_cast<uint8_t>(charset[dist(rng)]);
            }
        );
        
        return result;
    }
} // namespace torrent