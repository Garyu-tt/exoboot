// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "companion/device.hpp"
#include <optional>
#include <string>

namespace companion {
// Adapter to the existing loopback IPMI gateway. It neither starts a gateway
// nor opens USB: the gateway's existing authenticated worker remains owner.
class GatewayClient final {
public:
    void connect(const std::wstring& validated_url);
    void disconnect() noexcept;
    bool connected() const noexcept {return connected_;}
    const std::wstring& origin() const noexcept {return origin_;}
    exui_wire_capabilities interface_capabilities();
    exui_theme_snapshot theme_snapshot();
    std::vector<exui_theme_event> theme_events(exui_version,std::uint64_t origin=0,std::uint64_t transaction=0);
    exui_theme_event theme_apply(const exui_theme_request&);
    FeatureObservation feature_read(const std::string&);
    exui_version feature_change(const std::string&,const exui_change&);
private:
    std::wstring origin_,host_;
    unsigned short port_{};
    bool connected_{},negotiated_{};
    std::optional<std::uint64_t> gateway_epoch_;
    exui_wire_reply request(std::uint32_t,exui_version={},const exui_theme_request* =nullptr);
    exui_wire_reply exchange(std::uint32_t,std::span<const std::uint8_t>);
    exui_wire_reply feature_request(const std::string&,const exui_change*);
};
}
