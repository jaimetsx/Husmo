#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace husmo {

using ByteSpan = std::span<const std::uint8_t>;

// Sequential reader over untrusted bytes. Every read checks the remaining
// length first and returns std::nullopt instead of reading past the end; a
// failed read does not advance the position.
class ByteReader {
public:
    explicit ByteReader(ByteSpan data) noexcept : data_(data) {}

    [[nodiscard]] std::size_t position() const noexcept { return position_; }
    [[nodiscard]] std::size_t remaining() const noexcept { return data_.size() - position_; }
    [[nodiscard]] ByteSpan rest() const noexcept { return data_.subspan(position_); }

    [[nodiscard]] std::optional<std::uint8_t> read_u8() noexcept {
        if (remaining() < 1) {
            return std::nullopt;
        }
        return data_[position_++];
    }

    [[nodiscard]] std::optional<std::uint16_t> read_u16_be() noexcept {
        return read_integer<std::uint16_t>(Order::Big);
    }
    [[nodiscard]] std::optional<std::uint32_t> read_u32_be() noexcept {
        return read_integer<std::uint32_t>(Order::Big);
    }
    [[nodiscard]] std::optional<std::uint16_t> read_u16_le() noexcept {
        return read_integer<std::uint16_t>(Order::Little);
    }
    [[nodiscard]] std::optional<std::uint32_t> read_u32_le() noexcept {
        return read_integer<std::uint32_t>(Order::Little);
    }

    [[nodiscard]] std::optional<ByteSpan> read_bytes(std::size_t count) noexcept {
        if (remaining() < count) {
            return std::nullopt;
        }
        const ByteSpan bytes = data_.subspan(position_, count);
        position_ += count;
        return bytes;
    }

    [[nodiscard]] bool skip(std::size_t count) noexcept {
        if (remaining() < count) {
            return false;
        }
        position_ += count;
        return true;
    }

private:
    enum class Order { Big, Little };

    template <typename T>
    [[nodiscard]] std::optional<T> read_integer(Order order) noexcept {
        if (remaining() < sizeof(T)) {
            return std::nullopt;
        }
        T value = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            const std::size_t index = order == Order::Big ? i : sizeof(T) - 1 - i;
            value = static_cast<T>((value << 8) | data_[position_ + index]);
        }
        position_ += sizeof(T);
        return value;
    }

    ByteSpan data_;
    std::size_t position_ = 0;
};

}  // namespace husmo
