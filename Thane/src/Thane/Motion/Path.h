#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

#include <Core/ThaneInternal.h>
#include <Math/Math.h>

namespace Thane {
    class FieldAnimations;
    struct TransformComponent;

    struct PathOptions {
        bool IsCurved = false;
        bool IsClosed = false;
    };

    class Path {
    public:
        static constexpr float Nearest = std::numeric_limits<float>::lowest();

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
        struct Source {
            std::weak_ptr<FieldAnimations> InScene;
            uint32_t EntityID = 0;
            uint32_t Version = 0;
        };

        static bool AreNumbers(const std::vector<Vec3f>& points);

        void PlaceFrom(const Path& local, const TransformComponent& world);
        const std::vector<Vec3f>& GetLine() const { return m_Line; }
        std::vector<float> GetPointDistances() const;

        void SetSource(const Source& source) { m_Source = source; }
        const Source& GetSource() const { return m_Source; }

    private:
        struct Spot {
            size_t Piece = 0;
            float Part = 0.0f;
        };

        struct Nearby {
            size_t Piece = 0;
            bool IsAtEnd = false;

            float Distance = 0.0f;
            float Gap = 0.0f;
        };

        void CurveLine();
        void Measure();

        bool HasPointsOrReport() const;
        void ReportNumber() const;
        Spot FindSpot(float distance) const;

        Vec3f GetPieceDirection(size_t piece) const;
        Nearby FindNearestOnPiece(size_t piece, const Vec3f& place) const;
        size_t FindNextPiece(const Nearby& from, float gap) const;
        Nearby FindSmallestGap(const Vec3f& place, float rounding) const;

        std::vector<Vec3f> m_Points;
        PathOptions m_Options;
        Source m_Source;

        std::vector<Vec3f> m_Line;
        std::vector<size_t> m_PointsOnLine;
        std::vector<float> m_Distances;
        float m_FarthestFromZero = 0.0f;

        mutable bool m_HasReportedNoPoints = false;
        mutable bool m_HasReportedNumber = false;
    };
}
