#pragma once

#include <concepts>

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


} // namespace torrent