#include "PathOutlines.h"

#include <cmath>

#include <Graphics/Renderer2D.h>
#include <Motion/PathComponent.h>
#include <Scene/Scene.h>

namespace Thane {
    static constexpr uint32_t s_ColorSteps = 32;
    static constexpr float s_VisibleBend = MATH_PI / 15.0f;
    static constexpr float s_MarkPart = 0.05f;
    static constexpr float s_LoneMarkSize = 0.25f;

    static bool s_Enabled = false;

    static const Vec4f s_StartColor = { 1.0f, 0.9f, 0.1f, 1.0f };
    static const Vec4f s_EndColor = { 0.2f, 0.4f, 1.0f, 1.0f };
    static const Vec4f s_MarkColor = { 1.0f, 1.0f, 1.0f, 1.0f };

    void PathOutlines::SetEnabled(bool enabled) {
        s_Enabled = enabled;
    }

    bool PathOutlines::IsEnabled() {
        return s_Enabled;
    }

    // Where they are drawn, which is a bit beside where they are while a body moves between two steps
    std::vector<Path> PathOutlines::GetPaths(Scene& scene) {
        std::vector<Path> paths;
        auto view = scene.GetView<PathComponent>();
        for (entt::entity entity : view)
            paths.emplace_back().PlaceFrom(view.get<PathComponent>(entity).GetPathFromEntity(), Entity(entity, &scene).GetDrawnTransform());

        return paths;
    }

    static bool IsBendVisible(const Vec3f& before, const Vec3f& after) {
        static const float s_SmallestCosine = std::cos(s_VisibleBend);

        return Vec3f::Dot(before, after) < s_SmallestCosine * Vec3f::Magnitude(before) * Vec3f::Magnitude(after);
    }

    // The color changes on the way, so it shows which way the path goes. A curve has many tiny pieces, and the renderer
    // draws only so many lines in a frame. So pieces are joined until the color changes or the bend can be seen
    static std::vector<PathOutlines::Line> GetColoredLines(const std::vector<Vec3f>& places, float length) {
        std::vector<PathOutlines::Line> lines;
        if (length == 0.0f)
            return lines;

        Vec3f from = places.front(), firstPiece;
        float fromDistance = 0.0f;
        auto addLineTo = [&](const Vec3f& to, float distance) {
            float part = (fromDistance + distance) * 0.5f / length;
            if (to != from)
                lines.push_back({ from, to, s_StartColor + (s_EndColor - s_StartColor) * Vec4f(part) });

            from = to;
            fromDistance = distance;
        };

        float distance = 0.0f;
        uint32_t step = 1;
        for (size_t i = 1; i < places.size(); i++) {
            const Vec3f& start = places[i - 1];
            Vec3f piece = places[i] - start;
            float end = distance + Vec3f::Magnitude(piece);

            if (IsBendVisible(firstPiece, piece))
                addLineTo(start, distance);
            if (from == start)
                firstPiece = piece;

            for (; step < s_ColorSteps && length * (float)step / (float)s_ColorSteps < end; step++) {
                float stepEnd = length * (float)step / (float)s_ColorSteps;
                addLineTo(start + piece * Vec3f((stepEnd - distance) / (end - distance)), stepEnd);
                firstPiece = piece;
            }

            distance = end;
        }
        addLineTo(places.back(), distance);

        return lines;
    }

    std::vector<PathOutlines::Line> PathOutlines::GetLines(const Path& path) {
        float length = path.GetLength();
        std::vector<Line> lines = GetColoredLines(path.GetLine(), length);

        const std::vector<Vec3f>& points = path.GetPoints();
        float size = length > 0.0f ? length / (float)points.size() * s_MarkPart : s_LoneMarkSize;
        for (const Vec3f& point : points) {
            for (const Vec3f& arm : { Vec3f(size, 0.0f, 0.0f), Vec3f(0.0f, size, 0.0f), Vec3f(0.0f, 0.0f, size) })
                lines.push_back({ point - arm, point + arm, s_MarkColor });
        }

        return lines;
    }

    void PathOutlines::Draw(const Path& path) {
        for (const Line& line : GetLines(path))
            Renderer2D::DrawLine(line.From, line.To, line.Color);
    }
}
