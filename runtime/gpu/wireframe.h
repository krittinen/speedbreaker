// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING).
#pragma once
#include <cstdint>

namespace gpu::wireframe
{
    inline bool SceneDepth(uint32_t base, uint32_t pitch, bool multisampled)
    {
        return (pitch == 1280 && (base == 1024 || base == 1312 || base == 1328)) ||
            (pitch == 640 && base == 1312 && multisampled);
    }

    inline bool MainColor(uint32_t base, uint32_t pitch)
    {
        return base == 0 && (pitch == 1280 || pitch == 640);
    }

    enum class DrawKind { None, Scene, FrontEnd };

    inline DrawKind Classify(bool sceneDepth, bool frontEnd, bool hasColor, bool mainColor)
    {
        if (sceneDepth && (!hasColor || mainColor))
            return DrawKind::Scene;
        if (frontEnd && hasColor && mainColor)
            return DrawKind::FrontEnd;
        return DrawKind::None;
    }
}
