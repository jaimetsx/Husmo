#include "husmo/ethernet.hpp"

#include <algorithm>
#include <format>

namespace husmo {

namespace {

[[nodiscard]] std::optional<MacAddress> read_mac(ByteReader& reader) noexcept {
    const auto bytes = reader.read_bytes(MacAddress{}.size());
    if (!bytes) {
        return std::nullopt;
    }
    MacAddress address{};
    std::ranges::copy(*bytes, address.begin());
    return address;
}

}  // namespace

std::string to_string(const MacAddress& address) {
    return std::format("{:02x}:{:02x}:{:02x}:{:02x}:{:02x}:{:02x}", address[0], address[1],
                       address[2], address[3], address[4], address[5]);
}

ParseResult<EthernetFrame> parse_ethernet(ByteSpan data) noexcept {
    ByteReader reader(data);
    const auto destination = read_mac(reader);
    const auto source = read_mac(reader);
    const auto type = reader.read_u16_be();
    if (!destination || !source || !type) {
        return ParseError::Truncated;
    }

    EthernetHeader header{.destination = *destination, .source = *source, .ether_type = *type};

    if (header.ether_type == ether_type::vlan) {
        const auto tag_control = reader.read_u16_be();
        const auto inner_type = reader.read_u16_be();
        if (!tag_control || !inner_type) {
            return ParseError::Truncated;
        }
        constexpr std::uint16_t vlan_id_mask = 0x0FFF;
        header.vlan_id = static_cast<std::uint16_t>(*tag_control & vlan_id_mask);
        header.ether_type = *inner_type;
    }

    return EthernetFrame{.header = header, .payload = reader.rest()};
}

}  // namespace husmo
