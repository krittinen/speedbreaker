// SpeedBreaker tests. GPL-3.0-or-later (see COPYING).
#include <gpu/wireframe.h>
#include <cassert>

int main()
{
    using namespace gpu::wireframe;
    auto scene = [](uint32_t depthBase, uint32_t depthPitch, bool multisampled,
                     bool hasColor, uint32_t colorBase, uint32_t colorPitch, bool frontEnd = false) {
        return Classify(SceneDepth(depthBase, depthPitch, multisampled), frontEnd, hasColor,
            hasColor && MainColor(colorBase, colorPitch));
    };
    assert(scene(1024, 1280, false, true, 0, 1280) == DrawKind::Scene);
    assert(scene(1312, 640, true, false, 0, 0) == DrawKind::Scene);
    assert(scene(1312, 640, false, false, 0, 0) == DrawKind::None);
    assert(scene(1024, 1280, false, true, 512, 1280) == DrawKind::None);
    assert(scene(0, 1600, false, true, 0, 1600) == DrawKind::None);
    assert(scene(0, 0, false, true, 0, 1280, true) == DrawKind::FrontEnd);
    assert(scene(0, 0, false, true, 0, 1280) == DrawKind::None);
    assert(scene(0, 0, false, true, 0, 320, true) == DrawKind::None);
}
