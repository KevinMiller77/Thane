#pragma once

#include <cstddef>
#include <vector>

#include <Core/ThaneInternal.h>
#include <Math/Math.h>

namespace Thane {
    struct TransformComponent;

    struct PathOptions {
        bool IsCurved = false;
        bool IsClosed = false;
    };

    class Path {
    public:
        Path() = default;
        explicit Path(const std::vector<Vec3f>& points, const PathOptions& options = {});

        const std::vector<Vec3f>& GetPoints() const { return m_Points; }
        bool IsCurved() const { return m_Options.IsCurved; }
        bool IsClosed() const { return m_Options.IsClosed; }

        float GetLength() const;
        Vec3f GetPoint(float distance) const;
        Vec3f GetDirection(float distance) const;
        float GetClosestDistance(const Vec3f& place) const;

    THANE_INTERNAL:
        static bool AreNumbers(const std::vector<Vec3f>& points);

        void PlaceFrom(const Path& local, const TransformComponent& world);
        const std::vector<Vec3f>& GetLine() const { return m_Line; }

    private:
        struct Spot {
            size_t Piece = 0;
            float Part = 0.0f;
        };

        void Measure();

        bool HasPointsOrReport() const;
        void ReportNumber() const;
        Spot FindSpot(float distance) const;

        Vec3f GetPieceDirection(size_t piece) const;

        std::vector<Vec3f> m_Points;
        PathOptions m_Options;

        std::vector<Vec3f> m_Line;
        std::vector<float> m_Distances;

        mutable bool m_HasReportedNoPoints = false;
        mutable bool m_HasReportedNumber = false;
    };
}
