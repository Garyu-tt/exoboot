// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "companion/protocol.hpp"
#include "companion/telemetry.hpp"
#include "exo_ui/wire.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace companion {

inline constexpr char firmware_reference[] = "575b521debadb94074cf71643db8207a4ccdf3e0 + negotiated shared-interface integration (source reference; installed revision unknown)";
inline constexpr wchar_t meapi_interface_guid[] = L"{2f04eaa7-451b-4e50-98a3-862b6f7b7b9d}";

enum class DeviceErrorCode {
    unavailable, invalid_argument, transport, timeout, cancelled, protocol,
    denied, busy, unsupported, authentication_required, session_lost, safety_gate,
    conflict, resync, indeterminate
};
class DeviceError : public std::runtime_error {
public:
    DeviceError(DeviceErrorCode code, const std::string& message);
    DeviceErrorCode code() const noexcept { return code_; }
private:
    DeviceErrorCode code_;
};

struct DeviceDescriptor {
    std::wstring path;
    std::wstring display_name;
    std::uint16_t vendor_id{}; // 0 means the PnP identity did not expose it.
    std::uint16_t product_id{};
};
struct PingStatus {
    std::uint32_t protocol_version{};
    std::uint32_t capability_word{}; // Opaque upstream PING value; not a feature bitmap.
};
struct BasicStatus {
    std::uint32_t chip_id{};
    bool sd_mounted{};
};
struct DeviceInfo {
    std::uint32_t implementation_revision{}; // Not a firmware semantic version.
    std::uint32_t ui_route{};
    std::uint32_t remote_pointer_samples{};
    bool power_allowed{};
};
using AbStatus = protocol::AbStatus;
using AbSlot = protocol::AbSlot;
using Slot = protocol::Slot;
using Digest = protocol::Digest;

struct WatchdogStatus {
    std::uint32_t completed_polls{};
    std::uint32_t overruns{};
    std::uint32_t max_poll_ms{};
    static constexpr std::uint32_t threshold_ms = 5000;
};
struct WatchdogEvidence {
    std::uint32_t timer9_ptv_raw{};
    std::uint32_t wdt4_config_raw{};
    // Raw observations cannot establish timer ownership or a recovery guarantee.
};
struct FeatureObservation { exui_value value{}; exui_version version{}; };
struct AbPreflight {
    AbStatus observed;
    Slot target{Slot::none};
    Digest sha256{};
};

// Firmware dependency: production has no qualified autonomous 60-second reset
// and rollback provider. The explicit manual-risk operation below does not
// establish that guarantee and does not reboot or confirm the trial image.
inline constexpr bool autonomous_60s_rollback_available = false;
// Qualified automatic-recovery release; not the explicit manual-risk path.
inline constexpr bool production_update_install_available = false;

enum class ManualUpdateRisk { unacknowledged, accept_unqualified_rollback };
enum class ManualUpdatePhase {
    validating, checking_state, uploading, staging, preflight, activating, verifying, complete
};
struct ManualUpdateProgress {
    ManualUpdatePhase phase{ManualUpdatePhase::validating};
    std::uint32_t transferred{};
    std::uint32_t total{};
};
using ManualUpdateProgressCallback = std::function<void(const ManualUpdateProgress&)>;
struct ManualUpdateReceipt {
    AbStatus before; // Exact state observed before staging.
    AbStatus after;  // Verified native journal state with the inactive trial armed.
    Slot target{Slot::none};
    Digest sha256{};
};

class DeviceClient {
public:
    DeviceClient();
    ~DeviceClient();
    DeviceClient(const DeviceClient&) = delete;
    DeviceClient& operator=(const DeviceClient&) = delete;
    DeviceClient(DeviceClient&&) = delete;
    DeviceClient& operator=(DeviceClient&&) = delete;

    static std::vector<DeviceDescriptor> enumerate();

    // Blocking USB I/O with transfer deadlines: call from the application's
    // worker, never the UI thread. Cancellation drains pending driver I/O
    // before releasing its storage; a faulty driver may delay that completion.
    // Exactly one explicitly selected WinUSB device is opened.
    // A successful connect establishes EMH1 only, not privileged authentication.
    void connect(const std::wstring& device_path);
    void disconnect() noexcept;
    bool connected() const noexcept;
    bool authenticated() const noexcept;
    std::wstring path() const;

    // Import the owner's existing 32-byte provisioned key. No pairing key is
    // generated and no key is written to the console. Storage belongs to the UI
    // service (DPAPI). Privileged calls lazily challenge/verify the imported key.
    void set_key(std::span<const std::uint8_t> key);
    void clear_key() noexcept;
    bool has_key() const noexcept;

    PingStatus ping();
    BasicStatus status();
    DeviceInfo info();
    AbStatus ab_status();
    WatchdogStatus watchdog_status();
    WatchdogEvidence watchdog_evidence();
    TelemetrySnapshotV1 telemetry_snapshot();
    // New negotiated interface extension. Legacy firmware returns unsupported;
    // writes require a successful probe in this exact authenticated session.
    exui_wire_capabilities interface_capabilities();
    exui_theme_snapshot theme_snapshot();
    std::vector<exui_theme_event> theme_events(exui_version after,std::uint64_t editor_origin=0,std::uint64_t transaction=0);
    exui_theme_event theme_apply(const exui_theme_request& request);
    FeatureObservation feature_read(const std::string& id);
    exui_version feature_change(const std::string& id,const exui_change&);
    // Read-only inspection of an image ALREADY staged by an external authorized
    // process. This method neither stages nor activates firmware.
    AbPreflight inspect_staged_update(const Digest& digest);

    // Explicit owner action only: a validated Native Nyx image, its SHA256,
    // and the caller's session-bound A/B observation are required. The firmware
    // writes the inactive image, validates it, and arms its own A/B journal.
    // This updates Nyx only, never a ZIP, main payload, modchip or NAND.
    // Every mutation is sent at most once. After an uncertain response or
    // unproven readback, the session is retired and indeterminate is reported.
    // Reconnect and inspect before a NEW explicit user decision; never retry.
    // The progress callback runs on this worker and may hold the device lock;
    // it must not re-enter DeviceClient (cancel() is allowed). Callback
    // exceptions are ignored so presentation cannot change an update outcome.
    ManualUpdateReceipt install_manual_risk(std::span<const std::uint8_t> bytes,
        const Digest& digest, const AbStatus& expected_before, ManualUpdateRisk risk,
        const ManualUpdateProgressCallback& progress = {});

    // Thread-safe signal for an active I/O operation. Pending USB I/O is drained
    // before buffers/handles are released; cancelled sessions require reconnect.
    // The caller must join its worker before destroying this object.
    void cancel() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace companion
