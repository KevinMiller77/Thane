#pragma once

#include <cstddef>
#include <vector>

#include <Math/Math.h>

namespace Thane {
    struct PathOptions {
        bool IsClosed = false;
    };

    class Path {
    public:
        Path() = default;
        explicit Path(const std::vector<Vec3f>& points, const PathOptions& options = {});

        const std::vector<Vec3f>& GetPoints() const { return m_Points; }
        bool IsClosed() const { return m_Options.IsClosed; }

        float GetLength() const;
        Vec3f GetPoint(float distance) const;
        Vec3f GetDirection(float distance) const;
        float GetClosestDistance(const Vec3f& place) const;

    private:
        struct Spot {
            size_t Piece = 0;
            float Part = 0.0f;
        };

        void Measure();

        bool HasPointsOrReport() const;
        void ReportNumber() const;
        Spot FindSpot(float distance) const;

        std::vector<Vec3f> m_Points;
        PathOptions m_Options;

        std::vector<Vec3f> m_Line;
        std::vector<float> m_Distances;

        mutable bool m_HasReportedNoPoints = false;
        mutable bool m_HasReportedNumber = false;
    };
}
