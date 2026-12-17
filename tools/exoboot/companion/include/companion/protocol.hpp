// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <vector>

namespace companion::protocol {

// Port of the upstream EMH1/EMX1/EMR1 wire contract, not a new protocol.
// Firmware reference: Garyu-tt/exoboot @ fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781.
inline constexpr std::size_t header_size = 24;
inline constexpr std::size_t payload_limit = 512;
inline constexpr std::size_t frame_size = header_size + payload_limit;
inline constexpr std::size_t authenticated_body_limit = 480;
inline constexpr std::uint32_t hello_magic = 0x31484d45;
inline constexpr std::uint32_t request_magic = 0x31584d45;
inline constexpr std::uint32_t reply_magic = 0x31524d45;
using Digest = std::array<std::uint8_t, 32>;
using Frame = std::array<std::uint8_t, frame_size>;

enum class LinkStatus : std::uint32_t { ok = 0, full = 1, denied = 2, bad_request = 3 };

class ProtocolError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct Reply {
    LinkStatus status{};
    std::uint32_t a{};
    std::uint32_t b{};
    std::vector<std::uint8_t> data;
};

std::uint32_t read_u32(std::span<const std::uint8_t> bytes, std::size_t offset = 0);
void append_u32(std::vector<std::uint8_t>& bytes, std::uint32_t value);
std::vector<std::uint8_t> words(std::initializer_list<std::uint32_t> values);
std::uint32_t crc32(std::span<const std::uint8_t> bytes) noexcept;
Frame hello(std::uint32_t generation);
Frame request(std::uint32_t generation, std::uint32_t sequence,
              std::span<const std::uint8_t> payload);
Reply decode_reply(std::span<const std::uint8_t> bytes, std::uint32_t generation,
                   std::uint32_t sequence);

// Pure validation for the fixed v1 A/B reply. Unknown fields are rejected.
enum class Slot : std::uint32_t { a = 0, b = 1, none = 2 };
struct AbSlot {
    bool image_valid{};
    bool matches_journal{};
    Digest sha256{};
    bool operator==(const AbSlot&) const = default;
};
struct AbStatus {
    std::uint32_t sequence{};
    Slot confirmed{Slot::none};
    Slot trial{Slot::none};
    std::uint32_t attempts_remaining{};
    Slot running{Slot::none};
    std::uint32_t record_index{};
    std::array<AbSlot, 2> slots{};
    bool operator==(const AbStatus&) const = default;
};
AbStatus decode_ab_status(const Reply& reply);

// Pure predicates used by the explicit updater and its offline regression
// tests. Native accepts the current N tag and the upstream legacy zero tag;
// a Safe build, arbitrary payload, or oversized image is not a Native Nyx.
// This is header/profile validation, not publisher or hardware qualification.
bool native_nyx_image_compatible(std::span<const std::uint8_t> image) noexcept;
bool ab_update_ready(const AbStatus& state) noexcept;
bool ab_staging_preserves_confirmed(const AbStatus& before, const AbStatus& staged,
                                   const Digest& digest) noexcept;
bool ab_activation_matches(const AbStatus& staged, const AbStatus& activated,
                           const Digest& digest) noexcept;

} // namespace companion::protocol
