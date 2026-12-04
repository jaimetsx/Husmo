#pragma once

#include <type_traits>
#include <utility>
#include <variant>

namespace husmo {

// Holds either a value or an error, in the spirit of C++23 std::expected.
// Parsers return it instead of throwing: malformed input is an expected
// condition, not an exceptional one.
template <typename T, typename E>
class [[nodiscard]] Result {
    static_assert(!std::is_same_v<T, E>, "value and error types must differ");

public:
    Result(T value) : storage_(std::in_place_index<0>, std::move(value)) {}
    Result(E error) : storage_(std::in_place_index<1>, std::move(error)) {}

    [[nodiscard]] bool has_value() const noexcept { return storage_.index() == 0; }
    explicit operator bool() const noexcept { return has_value(); }

    [[nodiscard]] const T& value() const& { return std::get<0>(storage_); }
    [[nodiscard]] T& value() & { return std::get<0>(storage_); }
    [[nodiscard]] T&& value() && { return std::get<0>(std::move(storage_)); }

    [[nodiscard]] const E& error() const& { return std::get<1>(storage_); }

    [[nodiscard]] const T& operator*() const& { return value(); }
    [[nodiscard]] T& operator*() & { return value(); }
    [[nodiscard]] const T* operator->() const { return &value(); }
    [[nodiscard]] T* operator->() { return &value(); }

private:
    std::variant<T, E> storage_;
};

// Why a protocol header could not be parsed.
enum class ParseError {
    Truncated,            // fewer bytes than the header needs
    InvalidVersion,       // e.g. an IPv4 header whose version field is not 4
    InvalidHeaderLength,  // a header length field below the protocol minimum
    InvalidTotalLength,   // a length field smaller than the header itself
};

template <typename T>
using ParseResult = Result<T, ParseError>;

}  // namespace husmo
