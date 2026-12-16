#pragma once

#include "Models.h"

Scene BuildScene(const MonitorInfo& monitor, const std::vector<WindowInfo>& windows, bool activeWindowOnly);
