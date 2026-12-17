#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace companion {
struct UpdatePackage {
    std::vector<std::uint8_t> nyx_image;
    std::array<std::uint8_t, 32> image_sha256{};
    std::string archive_sha256;
    std::string image_hash_text;
    std::string source_commit;
    std::string profile;
    bool publisher_authenticated{false};
    bool hardware_compatibility_verified{false};
};
// Recognizes the actual tools/package_exoboot_test.py overlay. Nothing is
// extracted onto disk and no device is opened or modified by these functions.
UpdatePackage ValidatePackage(std::span<const std::uint8_t> bytes,
    const std::function<void(double)>& progress = {});
UpdatePackage ReadAndValidatePackage(const std::wstring& path,
    const std::function<void(double)>& progress = {});
std::array<std::uint8_t,32> Sha256(std::span<const std::uint8_t> bytes);
std::string HexDigest(std::span<const std::uint8_t> digest);
}
