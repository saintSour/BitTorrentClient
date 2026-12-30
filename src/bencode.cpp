#include "bencode.hpp"
#include <charconv>

namespace bencode
{
    namespace {

        class Parser {
        private:
            std::string_view m_data;
            size_t m_pos;
        
        public:
            explicit Parser(std::string_view input) : m_data(input), m_pos(0) {}

            Value parse() {
                if (m_pos >= m_data.size()) {
                    throw std::runtime_error("Bencode: unexpected end of input");
                }

                size_t start = m_pos;
                char ch = m_data[m_pos];
                Value res;

                if (ch == 'i') {
                    res.data = parse_int();
                } else if (ch == 'l') {
                    res.data = parse_list();
                } else if (ch == 'd') {
                    res.data = parse_dict();
                } else if (ch >= '0' && ch <= '9') {
                    res.data = parse_string();
                } else {
                    throw std::runtime_error(std::string("Bencode: unexpected character '") + ch + "'");
                }

                res.raw_data = m_data.substr(start, m_pos - start);
                return res;
            }

            bool eof() const {
                return m_pos == m_data.size();
            }

        private:
            Integer parse_int() {
                m_pos++;
                size_t end = m_data.find('e', m_pos);

                if (end == std::string_view::npos) {
                    throw std::runtime_error("");/////////////////
                }

                std::string_view number = m_data.substr(m_pos, end - m_pos);

                if (number.empty()) {
                    throw std::runtime_error("");/////////////////
                }

                if ((number.size() > 1 && number[0] == '0') || number == "-0") {
                    throw std::runtime_error("");/////////////////
                }

                Integer val = 0;
                auto [ptr, ec] = std::from_chars(number.data(), number.data() + number.size(), val);
                if (ec != std::errc() || ptr != number.data() + number.size()) {
                    throw std::runtime_error("Bencode: failed to parse integer");
                }

                m_pos = end + 1;
                return val;
            }

            List parse_list() {
                m_pos++;
                List list;
                while (m_pos < m_data.size() && m_data[m_pos] != 'e') {
                    list.push_back(parse());
                }

                if (m_pos >= m_data.size()) {
                    throw std::runtime_error("");////////////////////
                }

                m_pos++;
                return list;
            }

            String parse_string() {
                size_t pos = m_data.find(':', m_pos);

                if (pos == std::string_view::npos) {
                    throw std::runtime_error("1");////////////////////
                }
                
                std::string_view len_str = m_data.substr(m_pos, pos - m_pos);
                size_t len = 0;

                if (len_str.size() > 1 && len_str[0] == '0') {
                    throw std::runtime_error("Bencode: leading zero in string length");
                }

                auto [ptr, ec] = std::from_chars(len_str.data(), len_str.data() + len_str.size(), len);
                if (ec != std::errc() || ptr != len_str.data() + len_str.size()) {
                    throw std::runtime_error("2");////////////////////
                }

                m_pos = pos + 1;
                if (len > m_data.size() - m_pos) {
                    throw std::runtime_error("3");////////////////////
                }

                String str(m_data.substr(m_pos, len));
                m_pos += len;
                return str;
            }

            Dict parse_dict() {
                m_pos++;
                Dict dict;

                while (m_pos < m_data.size() && m_data[m_pos] != 'e') {
                    if (m_data[m_pos] < '0' || m_data[m_pos] > '9') {
                        throw std::runtime_error("4");////////////////////
                    }

                    String key = parse_string();
                    Value val = parse();
                    dict.emplace(std::move(key), std::move(val));
                }

                if (m_pos >= m_data.size()) {
                    throw std::runtime_error("5");////////////////////
                }

                m_pos++;
                return dict;
            }
        };

    } // namespace

    Value decode(std::string_view input) {
        Parser parser(input);
        Value result = parser.parse();
        if (!parser.eof()) {
            throw std::runtime_error("Bencode: trailing data after root");
        }

        return result;
    }

} // namespace bencode
