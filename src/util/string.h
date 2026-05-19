// Copyright (c) 2019 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_UTIL_STRING_H
#define BITCOIN_UTIL_STRING_H

#include <attributes.h>
#include <span.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <locale>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace util {
/**
 * Replace every non-overlapping occurrence of `search` with `substitute`,
 * treating both literally; the replacement text is not searched again.
 */
void ReplaceAll(std::string &in_out, std::string_view search,
                std::string_view substitute);

/**
 * Split a string on any char found in separators, returning a vector.
 *
 * If sep does not occur in sp, a singleton with the entirety of sp is returned.
 *
 * Note that this function does not care about braces, so splitting
 * "foo(bar(1),2),3) on ',' will return {"foo(bar(1)", "2)", "3)"}.
 */
template <typename T = Span<const char>>
std::vector<T> Split(const Span<const char> &sp, std::string_view separators) {
    std::vector<T> ret;
    auto it = sp.begin();
    auto start = it;
    while (it != sp.end()) {
        if (separators.find(*it) != std::string::npos) {
            ret.emplace_back(start, it);
            start = it + 1;
        }
        ++it;
    }
    ret.emplace_back(start, it);
    return ret;
}

/** Split a string on every instance of sep, returning a vector.
 *
 * If sep does not occur in sp, a singleton with the entirety of sp is returned.
 *
 * Note that this function does not care about braces, so splitting
 * "foo(bar(1),2),3) on ',' will return {"foo(bar(1)", "2)", "3)"}.
 */
template <typename T = Span<const char>>
std::vector<T> Split(const Span<const char> &sp, char sep) {
    return Split<T>(sp, std::string_view{&sep, 1});
}

[[nodiscard]] inline std::vector<std::string> SplitString(std::string_view str,
                                                          char sep) {
    return Split<std::string>(str, sep);
}

[[nodiscard]] inline std::vector<std::string>
SplitString(std::string_view str, std::string_view separators) {
    return Split<std::string>(str, separators);
}

[[nodiscard]] inline std::string_view
TrimStringView(std::string_view str, std::string_view pattern = " \f\n\r\t\v") {
    std::string::size_type front = str.find_first_not_of(pattern);
    if (front == std::string::npos) {
        return {};
    }
    std::string::size_type end = str.find_last_not_of(pattern);
    return str.substr(front, end - front + 1);
}

[[nodiscard]] inline std::string
TrimString(std::string_view str, std::string_view pattern = " \f\n\r\t\v") {
    return std::string(TrimStringView(str, pattern));
}

[[nodiscard]] inline std::string_view
RemovePrefixView(std::string_view str, std::string_view prefix) {
    if (str.substr(0, prefix.size()) == prefix) {
        return str.substr(prefix.size());
    }
    return str;
}

[[nodiscard]] inline std::string_view
RemoveSuffixView(std::string_view str, std::string_view suffix) {
    if (str.ends_with(suffix)) {
        return str.substr(0, str.size() - suffix.size());
    }
    return str;
}

[[nodiscard]] inline std::string RemovePrefix(std::string_view str,
                                              std::string_view prefix) {
    return std::string(RemovePrefixView(str, prefix));
}

/**
 * Join a list of items
 *
 * @param list       The list to join
 * @param separator  The separator
 * @param unary_op   Apply this operator to each item in the list
 */
template <typename T, typename BaseType, typename UnaryOp>
auto Join(const std::vector<T> &list, const BaseType &separator,
          UnaryOp unary_op) -> decltype(unary_op(list.at(0))) {
    decltype(unary_op(list.at(0))) ret;
    for (size_t i = 0; i < list.size(); ++i) {
        if (i > 0) {
            ret += separator;
        }
        ret += unary_op(list.at(i));
    }
    return ret;
}

template <typename T, typename T2>
T Join(const std::vector<T> &list, const T2 &separator) {
    return Join(list, separator, [](const T &i) { return i; });
}

// Explicit overload needed for c_str arguments, which would otherwise cause a
// substitution failure in the template above.
inline std::string Join(const std::vector<std::string> &list,
                        std::string_view separator) {
    return Join<std::string>(list, separator);
}

/**
 * Create an unordered multi-line list of items.
 */
inline std::string MakeUnorderedList(const std::vector<std::string> &items) {
    return Join(items, "\n",
                [](const std::string &item) { return "- " + item; });
}

/**
 * Check if a string does not contain any embedded NUL (\0) characters
 */
[[nodiscard]] inline bool ContainsNoNUL(std::string_view str) noexcept {
    for (auto c : str) {
        if (c == 0) {
            return false;
        }
    }
    return true;
}

/**
 * Locale-independent version of std::to_string
 */
template <typename T> std::string ToString(const T &t) {
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << t;
    return oss.str();
}

/**
 * Check whether a container begins with the given prefix.
 */
template <typename T1, size_t PREFIX_LEN>
[[nodiscard]] inline bool
HasPrefix(const T1 &obj, const std::array<uint8_t, PREFIX_LEN> &prefix) {
    return obj.size() >= PREFIX_LEN &&
           std::equal(std::begin(prefix), std::end(prefix), std::begin(obj));
}

struct LineReader {
    const std::span<const std::byte>::iterator start;
    const std::span<const std::byte>::iterator end;
    const size_t max_line_length;
    std::span<const std::byte>::iterator it;

    explicit LineReader(std::span<const std::byte> buffer,
                        size_t max_line_length);
    explicit LineReader(std::string_view str, size_t max_line_length)
        : LineReader{std::as_bytes(std::span{str}), max_line_length} {}

    /**
     * Returns a string from current iterator position up to (but not
     * including) next \n and advances iterator to the character following the
     * \n on success. Will not return a line longer than max_line_length.
     * @returns the next string from the buffer.
     *          std::nullopt if end of buffer is reached without finding a \n.
     * @throws a std::runtime_error if max_line_length + 1 bytes are read
     * without finding \n.
     */
    std::optional<std::string_view> ReadLine() LIFETIMEBOUND;

    /**
     * Returns string from current iterator position of specified length
     * if possible and advances iterator on success.
     * May exceed max_line_length but will not read past end of buffer.
     * @param[in]   len     The number of bytes to read from the buffer
     * @returns a string of the expected length.
     * @throws a std::runtime_error if there is not enough data in the buffer.
     */
    std::string_view ReadLength(size_t len) LIFETIMEBOUND;

    /**
     * Returns remaining size of bytes in buffer
     */
    size_t Remaining() const;

    /**
     * Returns number of bytes already read from buffer
     */
    size_t Consumed() const;
};
} // namespace util

#endif // BITCOIN_UTIL_STRING_H
