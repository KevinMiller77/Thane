#include "Path.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_SamePlacePart = 0.000001f;

    static bool IsFinite(const Vec3f& place) {
        return std::isfinite(place.X) && std::isfinite(place.Y) && std::isfinite(place.Z);
    }

    // A point worked out with sin and cos can lie a tiny bit beside the one it should be
    static std::vector<Vec3f> GetWithoutRepeats(const std::vector<Vec3f>& points, bool isClosed) {
        float size = 0.0f;
        for (const Vec3f& point : points)
            size = std::fmax(size, Vec3f::Magnitude(point - points.front()));

        auto isSame = [&](const Vec3f& first, const Vec3f& second) { return Vec3f::Magnitude(first - second) <= size * s_SamePlacePart; };

        std::vector<Vec3f> places;
        for (const Vec3f& point : points) {
            if (places.empty() || !isSame(places.back(), point))
                places.push_back(point);
        }

        while (isClosed && places.size() > 1 && isSame(places.back(), places.front()))
            places.pop_back();

        return places;
    }

    Path::Path(const std::vector<Vec3f>& points, const PathOptions& options)
        : m_Options(options) {
        if (!std::all_of(points.begin(), points.end(), IsFinite)) {
            LOG_ERR("[Path] A point of a path isn't a number, so the path has no points\n");
            return;
        }

        m_Points = points;
        m_Line = GetWithoutRepeats(points, options.IsClosed);
        if (m_Options.IsClosed && m_Line.size() > 1)
            m_Line.push_back(m_Line.front());

        Measure();
    }

    void Path::Measure() {
        m_Distances.clear();

        double distance = 0.0;
        for (size_t i = 0; i < m_Line.size(); i++) {
            if (i > 0)
                distance += Vec3f::Magnitude(m_Line[i] - m_Line[i - 1]);

            m_Distances.push_back((float)distance);
        }
    }

    float Path::GetLength() const {
        return m_Distances.empty() ? 0.0f : m_Distances.back();
    }

    bool Path::HasPointsOrReport() const {
        if (m_Line.empty() && !std::exchange(m_HasReportedNoPoints, true))
            LOG_ERR("[Path] A path without points is used. It leads nowhere\n");

        return !m_Line.empty();
    }

    void Path::ReportNumber() const {
        if (!std::exchange(m_HasReportedNumber, true))
            LOG_ERR("[Path] A path is asked for a distance or a place that isn't a number, so it gives its start\n");
    }

    // On a closed path it goes round, on an open one it stops at both ends
    Path::Spot Path::FindSpot(float distance) const {
        bool isPastTheEnd = std::isinf(distance) && !m_Options.IsClosed;
        if (!std::isfinite(distance) && !isPastTheEnd) {
            ReportNumber();
            return {};
        }

        if (m_Options.IsClosed && GetLength() > 0.0f) {
            distance = std::fmod(distance, GetLength());
            if (distance < 0.0f)
                distance += GetLength();
        }

        auto end = std::upper_bound(m_Distances.begin() + 1, m_Distances.end() - 1, distance);
        float from = *(end - 1), length = *end - from;

        Spot spot;
        spot.Piece = (size_t)(end - m_Distances.begin()) - 1;
        spot.Part = length > 0.0f ? std::clamp((distance - from) / length, 0.0f, 1.0f) : 0.0f;

        return spot;
    }

    Vec3f Path::GetPoint(float distance) const {
        if (!HasPointsOrReport())
            return {};
        if (m_Line.size() == 1)
            return m_Line.front();

        Spot spot = FindSpot(distance);
        const Vec3f& from = m_Line[spot.Piece];
        const Vec3f& to = m_Line[spot.Piece + 1];

        return spot.Part == 1.0f ? to : from + (to - from) * Vec3f(spot.Part);
    }

    Vec3f Path::GetDirection(float distance) const {
        if (!HasPointsOrReport() || m_Line.size() == 1)
            return {};

        size_t piece = FindSpot(distance).Piece;

        return Vec3f::Normalize(m_Line[piece + 1] - m_Line[piece]);
    }

    float Path::GetClosestDistance(const Vec3f& place) const {
        if (!HasPointsOrReport())
            return 0.0f;

        if (!IsFinite(place)) {
            ReportNumber();
            return 0.0f;
        }

        float closest = 0.0f;
        float closestSquare = std::numeric_limits<float>::infinity();
        for (size_t i = 0; i + 1 < m_Line.size(); i++) {
            Vec3f along = m_Line[i + 1] - m_Line[i], toPlace = place - m_Line[i];
            float square = Vec3f::Dot(along, along);
            float part = square > 0.0f ? std::clamp(Vec3f::Dot(toPlace, along) / square, 0.0f, 1.0f) : 0.0f;

            Vec3f gap = toPlace - along * Vec3f(part);
            float gapSquare = Vec3f::Dot(gap, gap);
            if (gapSquare < closestSquare) {
                closestSquare = gapSquare;
                closest = m_Distances[i] + (m_Distances[i + 1] - m_Distances[i]) * part;
            }
        }

        return closest;
    }
}
