#pragma once
#include <filesystem>
#include "scssdk_telemetry.h"

namespace gtGarage {
#ifdef GT_ENABLE_GARAGE_REPAIRS
void initialize(scs_log_t log, const std::filesystem::path& settingsFolder) noexcept;
void event(scs_event_t event);
void placement(const scs_value_t* value);
void shutdown() noexcept;
#else
inline void initialize(scs_log_t, const std::filesystem::path&) noexcept {}
inline void event(scs_event_t) {}
inline void placement(const scs_value_t*) {}
inline void shutdown() noexcept {}
#endif
}
