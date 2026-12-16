#pragma once

#include "Models.h"
#include "Settings.h"
#include <d2d1_1.h>

class DecorationEngine {
public:
    void Draw(ID2D1DeviceContext* context, const Scene& scene, const Settings& settings, double nowSeconds);

private:
    void DrawGarland(ID2D1DeviceContext* context, const SurfaceTarget& target, const Settings& settings, double nowSeconds, float scale);
    void DrawBranch(ID2D1DeviceContext* context, D2D1_POINT_2F origin, float length, float angle, bool mirror, float scale, float opacity);
};
