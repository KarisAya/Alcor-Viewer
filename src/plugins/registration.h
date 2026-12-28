#pragma once

#include <alcor/registry.h>

namespace Plugins {
// Validate the entire activation before publishing any actions.
QString validateRegistration(const Alcor::PluginRegistry& registry);
}  // namespace Plugins
