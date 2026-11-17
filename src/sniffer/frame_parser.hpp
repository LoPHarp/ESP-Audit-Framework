#pragma once

#include "sniffer.hpp"

#include <span>
#include <optional>
#include <cstdint>

class FrameParser
{
public:
    static std::optional<FrameVariant> Parse(std::span<const uint8_t> buffer, int8_t rssi);

private:
    static bool ParseBeaconTags(std::span<const uint8_t> payload, BeaconFrame& beacon); 
    static bool ParseProbeRequestTags(std::span<const uint8_t> payload, ProbeRequestFrame& probe);
    static void ParseRSN(std::span<const uint8_t> rsnData, SecurityInfo& sec);
};