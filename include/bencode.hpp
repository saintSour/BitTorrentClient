#pragma once

#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
#include <stdexcept>

namespace bencode {

    struct Value;

    using Integer = int64_t;
    using String = std::string;
    using List = std::vector<Value>;
    using Dict = std::map<std::string, Value>;

    template <typename T>
    concept BencodeType = std::same_as<T, Integer> || std::same_as<T, String> || 
        std::same_as<T, List> || std::same_as<T, Dict>;

    struct Value {
        std::variant<Integer, String, List, Dict> data;
        std::string_view raw_data;

        template <typename T>
        static constexpr const char* type_name() noexcept {
            if constexpr (std::is_same_v<T, Integer>) return "integer";
            else if constexpr (std::is_same_v<T, String>) return "string";
            else if constexpr (std::is_same_v<T, List>) return "list";
            else return "dict";
        }

        template <BencodeType T>
        bool is() const noexcept{
            return std::holds_alternative<T>(data);
        }

        template <BencodeType T>
        using ReturnType = std::conditional_t<std::is_same_v<T, Integer>, Integer, const T&>;

        template <BencodeType T>
        ReturnType<T> as() const {
            if (!is<T>()) {
                throw std::runtime_error(std::string("Bencode: expected ") + type_name<T>());
            }
            return std::get<T>(data);
        }
    };

    Value decode(std::string_view input);

} // namespace bencode