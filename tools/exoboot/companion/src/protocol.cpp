// SPDX-License-Identifier: GPL-2.0-only
#include "companion/protocol.hpp"

#include <algorithm>
#include <limits>
#include <string>

namespace companion::protocol {
namespace {
void put_u32(std::span<std::uint8_t> bytes, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i != 4; ++i) bytes[offset + i] = static_cast<std::uint8_t>(value >> (i * 8));
}

std::uint32_t crc_update(std::uint32_t state, std::span<const std::uint8_t> bytes) noexcept {
    for (auto byte : bytes) {
        state ^= byte;
        for (unsigned i = 0; i != 8; ++i)
            state = (state >> 1) ^ (0xedb88320u & (0u - (state & 1u)));
    }
    return state;
}

std::uint32_t frame_crc(std::span<const std::uint8_t> bytes, std::size_t payload_length) noexcept {
    auto state = crc_update(~0u, bytes.first(20));
    return ~crc_update(state, bytes.subspan(header_size, payload_length));
}

bool nonzero(std::span<const std::uint8_t> bytes) noexcept {
    return std::any_of(bytes.begin(), bytes.end(), [](auto b) { return b != 0; });
}

bool ab_state_valid(const AbStatus& state) noexcept {
    const auto good = static_cast<std::uint32_t>(state.confirmed);
    const auto trial = static_cast<std::uint32_t>(state.trial);
    const auto running = static_cast<std::uint32_t>(state.running);
    if (!state.sequence || good > 1 || trial > 2 || running > 2 ||
        state.record_index > 1 || (trial == 2 && state.attempts_remaining) ||
        (trial != 2 && (trial == good || state.attempts_remaining > 2))) return false;
    for (const auto& slot : state.slots) {
        if (slot.image_valid != nonzero(slot.sha256) ||
            (slot.matches_journal && !slot.image_valid)) return false;
    }
    return true;
}

void validate_generation(std::uint32_t generation) {
    if (!generation) throw ProtocolError("MEAPI generation must be nonzero");
}
} // namespace

std::uint32_t read_u32(std::span<const std::uint8_t> bytes, std::size_t offset) {
    if (offset > bytes.size() || bytes.size() - offset < 4)
        throw ProtocolError("Truncated little-endian word");
    return std::uint32_t(bytes[offset]) | (std::uint32_t(bytes[offset + 1]) << 8) |
           (std::uint32_t(bytes[offset + 2]) << 16) | (std::uint32_t(bytes[offset + 3]) << 24);
}

void append_u32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (unsigned i = 0; i != 4; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}

std::vector<std::uint8_t> words(std::initializer_list<std::uint32_t> values) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(values.size() * 4);
    for (auto value : values) append_u32(bytes, value);
    return bytes;
}

std::uint32_t crc32(std::span<const std::uint8_t> bytes) noexcept {
    return ~crc_update(~0u, bytes);
}

Frame hello(std::uint32_t generation) {
    validate_generation(generation);
    Frame frame{};
    put_u32(frame, 0, hello_magic);
    put_u32(frame, 8, generation);
    put_u32(frame, 20, frame_crc(frame, 0));
    return frame;
}

Frame request(std::uint32_t generation, std::uint32_t sequence,
              std::span<const std::uint8_t> payload) {
    validate_generation(generation);
    if (!sequence || sequence == std::numeric_limits<std::uint32_t>::max())
        throw ProtocolError("MEAPI request sequence is reserved");
    if (payload.empty() || payload.size() > payload_limit)
        throw ProtocolError("MEAPI payload size is outside the wire contract");
    Frame frame{};
    put_u32(frame, 0, request_magic);
    // All production desktop commands use the management lane (channel 0).
    put_u32(frame, 8, generation);
    put_u32(frame, 12, sequence);
    put_u32(frame, 16, static_cast<std::uint32_t>(payload.size()));
    std::copy(payload.begin(), payload.end(), frame.begin() + header_size);
    put_u32(frame, 20, frame_crc(frame, payload.size()));
    return frame;
}

Reply decode_reply(std::span<const std::uint8_t> bytes, std::uint32_t generation,
                   std::uint32_t sequence) {
    validate_generation(generation);
    if (sequence == std::numeric_limits<std::uint32_t>::max())
        throw ProtocolError("MEAPI reply sequence is reserved");
    if (bytes.size() != frame_size) throw ProtocolError("MEAPI reply is not one complete 536-byte slot");
    if (read_u32(bytes) != reply_magic || read_u32(bytes, 4) != 0 ||
        read_u32(bytes, 8) != generation || read_u32(bytes, 12) != sequence)
        throw ProtocolError("MEAPI reply identity does not match the active request");
    const auto length = read_u32(bytes, 16);
    if (length < 12 || length > payload_limit) throw ProtocolError("MEAPI reply payload length is invalid");
    if (nonzero(bytes.subspan(header_size + length)))
        throw ProtocolError("MEAPI reply padding must be zero");
    if (read_u32(bytes, 20) != frame_crc(bytes, length))
        throw ProtocolError("MEAPI reply CRC32 mismatch");
    const auto status = read_u32(bytes, header_size);
    if (status > static_cast<std::uint32_t>(LinkStatus::bad_request) || (status && length != 12))
        throw ProtocolError("MEAPI reply status or error payload is invalid");
    Reply result;
    result.status = static_cast<LinkStatus>(status);
    result.a = read_u32(bytes, header_size + 4);
    result.b = read_u32(bytes, header_size + 8);
    result.data.assign(bytes.begin() + header_size + 12, bytes.begin() + header_size + length);
    return result;
}

AbStatus decode_ab_status(const Reply& reply) {
    if (reply.status != LinkStatus::ok || reply.a != 1 || reply.b != 96 || reply.data.size() != 96)
        throw ProtocolError("A/B response is not the upstream v1 96-byte envelope");
    const auto& data = reply.data;
    const auto seq = read_u32(data);
    const auto good = read_u32(data, 4);
    const auto trial = read_u32(data, 8);
    const auto tries = read_u32(data, 12);
    const auto running = read_u32(data, 16);
    const auto mask = read_u32(data, 20);
    const auto match = read_u32(data, 24);
    const auto index = read_u32(data, 28);
    if (!seq || good > 1 || trial > 2 || running > 2 || index > 1 || mask > 3 ||
        (match & ~mask) || (trial == 2 && tries != 0) ||
        (trial != 2 && (trial == good || tries > 2)))
        throw ProtocolError("A/B journal state violates the upstream contract");
    AbStatus result;
    result.sequence = seq;
    result.confirmed = static_cast<Slot>(good);
    result.trial = static_cast<Slot>(trial);
    result.attempts_remaining = tries;
    result.running = static_cast<Slot>(running);
    result.record_index = index;
    for (unsigned i = 0; i != 2; ++i) {
        auto& slot = result.slots[i];
        slot.image_valid = (mask & (1u << i)) != 0;
        slot.matches_journal = (match & (1u << i)) != 0;
        std::copy_n(data.begin() + 32 + i * 32, 32, slot.sha256.begin());
        if (slot.image_valid != nonzero(slot.sha256))
            throw ProtocolError("A/B image-valid mask disagrees with its SHA256 evidence");
    }
    return result;
}

bool native_nyx_image_compatible(std::span<const std::uint8_t> image) noexcept {
    return image.size() >= 0xa0 && image.size() <= 2u * 1024u * 1024u &&
        image[0x98] == 'G' && image[0x99] == 'C' &&
        image[0x9a] == 'T' && image[0x9b] == 'C' &&
        (image[0x9f] == 0x4e || image[0x9f] == 0);
}

bool ab_update_ready(const AbStatus& state) noexcept {
    // Reserve arm + both boot attempts + final confirmation/rollback, exactly
    // as exoboot/core/nyx_ab.h::ab_arm does. No host timer substitutes for it.
    if (!ab_state_valid(state) || state.sequence > UINT32_MAX - 4u ||
        state.trial != Slot::none || state.running != state.confirmed) return false;
    const auto good = static_cast<unsigned>(state.confirmed);
    return state.slots[good].image_valid && state.slots[good].matches_journal;
}

bool ab_staging_preserves_confirmed(const AbStatus& before, const AbStatus& staged,
                                   const Digest& digest) noexcept {
    if (!ab_update_ready(before) || !ab_update_ready(staged) || !nonzero(digest)) return false;
    const auto good = static_cast<unsigned>(before.confirmed), target = 1u - good;
    if (staged.sequence != before.sequence || staged.confirmed != before.confirmed ||
        staged.running != before.running || staged.record_index != before.record_index ||
        staged.slots[good] != before.slots[good] || !staged.slots[target].image_valid ||
        staged.slots[target].sha256 != digest) return false;
    // Staging cannot change the journal's relationship to an unchanged image.
    if (before.slots[target].sha256 == digest)
        return staged.slots[target].matches_journal == before.slots[target].matches_journal;
    // If the old candidate matched its journal, replacing its hash breaks that
    // match until ACTIVATE. Otherwise the old journal digest is not exposed.
    return !before.slots[target].matches_journal || !staged.slots[target].matches_journal;
}

bool ab_activation_matches(const AbStatus& staged, const AbStatus& activated,
                           const Digest& digest) noexcept {
    if (!ab_update_ready(staged) || !ab_state_valid(activated) || !nonzero(digest)) return false;
    const auto good = static_cast<unsigned>(staged.confirmed), target = 1u - good;
    return staged.slots[target].image_valid && staged.slots[target].sha256 == digest &&
        activated.sequence == staged.sequence + 1u && activated.confirmed == staged.confirmed &&
        activated.trial == static_cast<Slot>(target) && activated.attempts_remaining == 2 &&
        activated.running == staged.running && activated.record_index == 1u - staged.record_index &&
        activated.slots[good] == staged.slots[good] && activated.slots[target].image_valid &&
        activated.slots[target].matches_journal && activated.slots[target].sha256 == digest;
}

} // namespace companion::protocol
