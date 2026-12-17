// SPDX-License-Identifier: GPL-2.0-only
#include "companion/protocol.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>

namespace p = companion::protocol;
namespace {
unsigned checks = 0;
void require(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
template<class Function>
void rejects(Function function, const char* message) {
    ++checks;
    try { function(); }
    catch (const p::ProtocolError&) { return; }
    throw std::runtime_error(message);
}
void put(p::Frame& frame, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i != 4; ++i) frame[offset + i] = static_cast<std::uint8_t>(value >> (i * 8));
}
void put(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i != 4; ++i) bytes[offset + i] = static_cast<std::uint8_t>(value >> (i * 8));
}
void repair_crc(p::Frame& frame) {
    std::vector<std::uint8_t> covered(frame.begin(), frame.begin() + 20);
    const auto count = p::read_u32(frame, 16);
    covered.insert(covered.end(), frame.begin() + 24, frame.begin() + 24 + count);
    put(frame, 20, p::crc32(covered));
}
p::Frame from_hex(std::string_view hex) {
    p::Frame frame{};
    const auto nibble = [](char ch) -> unsigned {
        if (ch >= '0' && ch <= '9') return static_cast<unsigned>(ch - '0');
        if (ch >= 'a' && ch <= 'f') return static_cast<unsigned>(ch - 'a' + 10);
        throw std::runtime_error("Invalid test hex");
    };
    require(hex.size() % 2 == 0 && hex.size() / 2 <= frame.size(), "Invalid test fixture length");
    for (std::size_t i = 0; i != hex.size() / 2; ++i)
        frame[i] = static_cast<std::uint8_t>(nibble(hex[i * 2]) * 16 + nibble(hex[i * 2 + 1]));
    return frame;
}
p::Reply ab_fixture() {
    p::Reply reply{p::LinkStatus::ok, 1, 96, p::words({7, 0, 2, 0, 0, 3, 1, 0})};
    reply.data.resize(96);
    std::fill(reply.data.begin() + 32, reply.data.begin() + 64, 0x42);
    std::fill(reply.data.begin() + 64, reply.data.end(), 0x91);
    return reply;
}

void test_golden_wire() {
    // Golden bytes generated independently by the upstream Python struct/zlib
    // encoding, generation 0x12345678. The remainder is exactly zero padding.
    const auto hello = from_hex("454d483100000000785634120000000000000000e3816f29");
    const auto request = from_hex("454d583100000000785634120100000004000000c8c00aab01000000");
    const auto reply = from_hex("454d52310000000078563412010000000c000000c0350ed0000000000100000003000000");
    require(p::hello(0x12345678) == hello, "HELLO differs from upstream golden bytes");
    require(p::request(0x12345678, 1, p::words({1})) == request, "PING differs from upstream golden bytes");
    const auto result = p::decode_reply(reply, 0x12345678, 1);
    require(result.status == p::LinkStatus::ok && result.a == 1 && result.b == 3 && result.data.empty(),
            "Golden PING receipt failed");
    const std::array<std::uint8_t, 9> standard{'1','2','3','4','5','6','7','8','9'};
    require(p::crc32(standard) == 0xcbf43926u, "CRC32 does not match the IEEE reference vector");
    require(p::crc32({}) == 0, "CRC32 of empty data must be zero");
    const auto le = p::words({0x01234567, 0x89abcdef});
    require(le == std::vector<std::uint8_t>({0x67,0x45,0x23,0x01,0xef,0xcd,0xab,0x89}),
            "Words are not encoded little-endian");
    require(p::read_u32(le, 4) == 0x89abcdef, "Little-endian parsing failed");
    rejects([&] { p::read_u32(le, 5); }, "Truncated word accepted");
    rejects([&] { p::read_u32(le, std::numeric_limits<std::size_t>::max()); }, "Overflowing offset accepted");

    rejects([] { p::hello(0); }, "Zero generation HELLO accepted");
    rejects([] { p::request(0, 1, p::words({1})); }, "Zero generation request accepted");
    rejects([] { p::request(1, 0, p::words({1})); }, "Reserved zero request sequence accepted");
    rejects([] { p::request(1, 0xffffffffu, p::words({1})); }, "Exhausted request sequence accepted");
    rejects([] { p::request(1, 1, {}); }, "Empty request payload accepted");
    const std::vector<std::uint8_t> too_large(513, 0);
    rejects([&] { p::request(1, 1, too_large); }, "Oversized request accepted");
    const std::vector<std::uint8_t> largest(512, 0xa5);
    const auto maximal = p::request(1, 0xfffffffeu, largest);
    require(p::read_u32(maximal, 16) == 512 && maximal.back() == 0xa5, "Valid maximum request rejected");

    for (std::size_t i = 0; i != reply.size(); ++i) {
        auto damaged = reply;
        damaged[i] ^= 1;
        rejects([&] { p::decode_reply(damaged, 0x12345678, 1); }, "A corrupted reply byte escaped validation");
    }
    rejects([&] { p::decode_reply(std::span(reply).first(535), 0x12345678, 1); }, "Truncated slot accepted");
    const std::vector<std::uint8_t> extra(537, 0);
    rejects([&] { p::decode_reply(extra, 0x12345678, 1); }, "Oversized slot accepted");
    rejects([&] { p::decode_reply(reply, 0x12345677, 1); }, "Stale generation accepted");
    rejects([&] { p::decode_reply(reply, 0x12345678, 2); }, "Stale sequence accepted");
    rejects([&] { p::decode_reply(reply, 0, 1); }, "Zero expected generation accepted");
    rejects([&] { p::decode_reply(reply, 0x12345678, 0xffffffffu); }, "Reserved reply sequence accepted");

    for (const auto offset : {std::size_t(0), std::size_t(4), std::size_t(8), std::size_t(12)}) {
        auto wrong_identity = reply;
        put(wrong_identity, offset, 9);
        repair_crc(wrong_identity);
        rejects([&] { p::decode_reply(wrong_identity, 0x12345678, 1); }, "Valid-CRC wrong identity accepted");
    }
    for (const auto length : {0u, 11u, 513u, 0xffffffffu}) {
        auto wrong_length = reply;
        put(wrong_length, 16, length);
        rejects([&] { p::decode_reply(wrong_length, 0x12345678, 1); }, "Invalid length accepted");
    }
    for (const auto status : {1u, 2u, 3u}) {
        auto error_reply = reply;
        put(error_reply, 24, status);
        repair_crc(error_reply);
        require(static_cast<unsigned>(p::decode_reply(error_reply, 0x12345678, 1).status) == status,
                "Known link error receipt rejected");
        put(error_reply, 16, 13);
        repair_crc(error_reply);
        rejects([&] { p::decode_reply(error_reply, 0x12345678, 1); }, "Error receipt with extra data accepted");
    }
    auto unknown_status = reply;
    put(unknown_status, 24, 4);
    repair_crc(unknown_status);
    rejects([&] { p::decode_reply(unknown_status, 0x12345678, 1); }, "Unknown link status accepted");
    auto maximum_reply = reply;
    put(maximum_reply, 16, 512);
    std::fill(maximum_reply.begin() + 36, maximum_reply.end(), 0x56);
    repair_crc(maximum_reply);
    const auto maximum = p::decode_reply(maximum_reply, 0x12345678, 1);
    require(maximum.data.size() == 500 && maximum.data.front() == 0x56 && maximum.data.back() == 0x56,
            "Maximum legal response payload was not preserved");
}

void test_ab_evidence() {
    const auto fixture = ab_fixture();
    const auto valid = p::decode_ab_status(fixture);
    require(valid.sequence == 7 && valid.confirmed == p::Slot::a && valid.trial == p::Slot::none &&
            valid.running == p::Slot::a && valid.attempts_remaining == 0 && valid.record_index == 0,
            "A/B journal fields parsed incorrectly");
    require(valid.slots[0].image_valid && valid.slots[0].matches_journal && valid.slots[1].image_valid &&
            !valid.slots[1].matches_journal && valid.slots[1].sha256.back() == 0x91,
            "A/B image and journal evidence were conflated");
    auto trial = fixture;
    put(trial.data, 8, 1); put(trial.data, 12, 2); put(trial.data, 28, 1);
    require(p::decode_ab_status(trial).trial == p::Slot::b, "Valid B trial rejected");
    auto unknown_running = fixture;
    put(unknown_running.data, 16, 2);
    require(p::decode_ab_status(unknown_running).running == p::Slot::none, "Unknown running slot was fabricated");
    auto unreadable = fixture;
    put(unreadable.data, 20, 0); put(unreadable.data, 24, 0);
    std::fill(unreadable.data.begin() + 32, unreadable.data.end(), 0);
    require(!p::decode_ab_status(unreadable).slots[0].image_valid, "Unreadable image was fabricated as valid");

    const std::pair<std::size_t, std::uint32_t> invalid_fields[]{
        {0,0}, {4,2}, {8,3}, {8,0}, {12,1}, {16,3}, {20,4}, {24,4}, {28,2}
    };
    for (const auto [offset, value] : invalid_fields) {
        auto bad = fixture;
        put(bad.data, offset, value);
        rejects([&] { p::decode_ab_status(bad); }, "Malformed A/B field accepted");
    }
    auto too_many_attempts = trial;
    put(too_many_attempts.data, 12, 3);
    rejects([&] { p::decode_ab_status(too_many_attempts); }, "Excess trial attempts accepted");
    auto zero_digest = fixture;
    std::fill(zero_digest.data.begin() + 32, zero_digest.data.begin() + 64, 0);
    rejects([&] { p::decode_ab_status(zero_digest); }, "Valid bit with absent digest accepted");
    auto absent_bit = fixture;
    put(absent_bit.data, 20, 1);
    rejects([&] { p::decode_ab_status(absent_bit); }, "Digest without valid bit accepted");
    auto invalid_envelope = fixture;
    invalid_envelope.a = 2;
    rejects([&] { p::decode_ab_status(invalid_envelope); }, "Unknown A/B schema accepted");
    invalid_envelope = fixture; invalid_envelope.b = 95;
    rejects([&] { p::decode_ab_status(invalid_envelope); }, "Invalid A/B size accepted");
    invalid_envelope = fixture; invalid_envelope.data.push_back(0);
    rejects([&] { p::decode_ab_status(invalid_envelope); }, "A/B response trailing data accepted");
    invalid_envelope = fixture; invalid_envelope.status = p::LinkStatus::denied;
    rejects([&] { p::decode_ab_status(invalid_envelope); }, "Denied A/B response accepted as evidence");
}

void test_native_update_guards() {
    // These are state receipts, never simulated USB writes or a claim that
    // firmware flashed. Expected transitions follow nyx_ab.h::ab_arm and the
    // independent Python Admin.activate() readback contract.
    std::vector<std::uint8_t> image(0xa0, 0);
    image[0x98] = 'G'; image[0x99] = 'C'; image[0x9a] = 'T'; image[0x9b] = 'C';
    image[0x9f] = 0x4e;
    require(p::native_nyx_image_compatible(image), "Current Native image tag rejected");
    image[0x9f] = 0;
    require(p::native_nyx_image_compatible(image), "Upstream legacy Native tag rejected");
    image[0x9f] = 0x53;
    require(!p::native_nyx_image_compatible(image), "Safe image accepted by Native updater");
    image[0x9f] = 0x7f;
    require(!p::native_nyx_image_compatible(image), "Unknown image profile accepted");
    image[0x9f] = 0x4e;
    for (const auto offset : {0x98u, 0x99u, 0x9au, 0x9bu}) {
        image[offset] ^= 1;
        require(!p::native_nyx_image_compatible(image), "Invalid Nyx header accepted");
        image[offset] ^= 1;
    }
    for (std::size_t n = 0; n < 0xa0; ++n)
        require(!p::native_nyx_image_compatible(std::span(image).first(n)), "Truncated Nyx header accepted");
    image.resize(2u * 1024u * 1024u);
    require(p::native_nyx_image_compatible(image), "Maximum upstream Nyx size rejected");
    image.push_back(0);
    require(!p::native_nyx_image_compatible(image), "Oversized Nyx image accepted");

    p::Digest candidate{};
    candidate.fill(0xab);
    const p::Digest empty{};
    for (unsigned good = 0; good < 2; ++good) {
        const auto target = 1u - good;
        auto before = p::decode_ab_status(ab_fixture());
        before.confirmed = before.running = static_cast<p::Slot>(good);
        before.slots[good].matches_journal = true;
        before.slots[target].matches_journal = false;
        before.record_index = good;
        require(p::ab_update_ready(before), "Confirmed healthy A/B state rejected");
        auto staged = before;
        staged.slots[target] = {true, false, candidate};
        require(p::ab_staging_preserves_confirmed(before, staged, candidate), "Valid inactive staging rejected");
        auto activated = staged;
        activated.sequence = 8;
        activated.record_index = 1u - before.record_index;
        activated.trial = static_cast<p::Slot>(target);
        activated.attempts_remaining = 2;
        activated.slots[target].matches_journal = true;
        require(p::ab_activation_matches(staged, activated, candidate), "Expected ab_arm receipt rejected");
        require(!p::ab_staging_preserves_confirmed(before, staged, empty), "Empty staging digest accepted");
        require(!p::ab_activation_matches(staged, activated, empty), "Empty activation digest accepted");

        const std::function<void(p::AbStatus&)> unsafe_before[]{
            [](auto& s) { s.sequence = 0; },
            [](auto& s) { s.sequence = UINT32_MAX - 3u; },
            [](auto& s) { s.sequence = UINT32_MAX; },
            [](auto& s) { s.confirmed = p::Slot::none; },
            [](auto& s) { s.running = p::Slot::none; },
            [](auto& s) { s.trial = s.confirmed; },
            [target](auto& s) { s.trial = static_cast<p::Slot>(target); s.attempts_remaining = 2; },
            [](auto& s) { s.attempts_remaining = 1; },
            [](auto& s) { s.record_index = 2; },
            [good](auto& s) { s.slots[good].matches_journal = false; },
            [good](auto& s) { s.slots[good].sha256.fill(0); },
            [good](auto& s) { s.slots[good].image_valid = false; },
            [](auto& s) { s.running = static_cast<p::Slot>(UINT32_MAX); },
        };
        for (const auto& damage : unsafe_before) {
            auto bad = before;
            damage(bad);
            require(!p::ab_update_ready(bad), "Unsafe before-state passed update gate");
            require(!p::ab_staging_preserves_confirmed(bad, staged, candidate), "Unsafe before-state passed staging proof");
            require(!p::ab_activation_matches(bad, activated, candidate), "Unsafe before-state passed activation proof");
        }
        auto last_safe = before;
        last_safe.sequence = UINT32_MAX - 4u;
        require(p::ab_update_ready(last_safe), "Last upstream sequence with reserved recovery space rejected");
        auto absent_inactive = before;
        absent_inactive.slots[target] = {};
        require(p::ab_update_ready(absent_inactive), "Missing inactive image prevented safe staging");
        require(p::ab_staging_preserves_confirmed(absent_inactive, staged, candidate), "First inactive image staging rejected");

        const std::function<void(p::AbStatus&)> staged_damage[]{
            [](auto& s) { ++s.sequence; },
            [target](auto& s) { s.confirmed = s.running = static_cast<p::Slot>(target); },
            [target](auto& s) { s.trial = static_cast<p::Slot>(target); s.attempts_remaining = 2; },
            [](auto& s) { s.record_index ^= 1u; },
            [good](auto& s) { s.slots[good].sha256[0] ^= 1; },
            [good](auto& s) { s.slots[good].matches_journal = false; },
            [target](auto& s) { s.slots[target].sha256[0] ^= 1; },
            [target](auto& s) { s.slots[target] = {}; },
        };
        for (const auto& damage : staged_damage) {
            auto bad = staged;
            damage(bad);
            require(!p::ab_staging_preserves_confirmed(before, bad, candidate), "Changed staged state passed proof");
        }
        auto same_candidate = staged;
        same_candidate.slots[target].matches_journal = true;
        require(!p::ab_staging_preserves_confirmed(staged, same_candidate, candidate),
                "Unchanged candidate changed its journal match without journal mutation");
        auto old_match = before;
        old_match.slots[target].matches_journal = true;
        require(!p::ab_staging_preserves_confirmed(old_match, same_candidate, candidate),
                "Changed candidate retained an impossible old journal match");

        const std::function<void(p::AbStatus&)> activation_damage[]{
            [](auto& s) { --s.sequence; },
            [](auto& s) { ++s.sequence; },
            [target](auto& s) { s.confirmed = static_cast<p::Slot>(target); },
            [](auto& s) { s.trial = p::Slot::none; s.attempts_remaining = 0; },
            [](auto& s) { s.attempts_remaining = 1; },
            [target](auto& s) { s.running = static_cast<p::Slot>(target); },
            [](auto& s) { s.record_index ^= 1u; },
            [good](auto& s) { s.slots[good].sha256[0] ^= 1; },
            [good](auto& s) { s.slots[good].matches_journal = false; },
            [target](auto& s) { s.slots[target].sha256[0] ^= 1; },
            [target](auto& s) { s.slots[target].matches_journal = false; },
            [target](auto& s) { s.slots[target].image_valid = false; },
        };
        for (const auto& damage : activation_damage) {
            auto bad = activated;
            damage(bad);
            require(!p::ab_activation_matches(staged, bad, candidate), "Unproven activation transition passed");
        }
        auto not_staged = staged;
        not_staged.slots[target].sha256[0] ^= 1;
        require(!p::ab_activation_matches(not_staged, activated, candidate), "Unobserved candidate activation accepted");
        auto rollover_before = staged, rollover_after = activated;
        rollover_before.sequence = UINT32_MAX;
        rollover_after.sequence = 0;
        require(!p::ab_activation_matches(rollover_before, rollover_after, candidate), "A/B sequence rollover accepted");
    }
}
} // namespace

int main() {
    try {
        test_golden_wire();
        test_ab_evidence();
        test_native_update_guards();
        std::cout << "MEAPI protocol: " << checks << " checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "MEAPI protocol test failed after " << checks << " checks: " << error.what() << '\n';
        return 1;
    }
}
