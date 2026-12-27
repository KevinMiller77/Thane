#pragma once

#include <vector>

#include <Core/ThaneInternal.h>
#include <Math/Math.h>
#include <Motion/Path.h>

namespace Thane {
    class Scene;

    class PathOutlines {
    public:
        static void SetEnabled(bool enabled);
        static bool IsEnabled();

        static void Draw(const Path& path);

    THANE_INTERNAL:
        struct Line {
            Vec3f From;
            Vec3f To;
            Vec4f Color;
        };

        static std::vector<Path> GetPaths(Scene& scene);
        static std::vector<Line> GetLines(const Path& path);
    };
}
