#include "Path.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <utility>

#include <Scene/Components.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_SamePlacePart = 0.000001f;
    static constexpr float s_SameGapPart = 0.000001f;
    static constexpr float s_SameDistancePart = 0.00000025f;
    static constexpr float s_ClosedPart = 0.00005f;
    static constexpr float s_ClosedPartOfPiece = 0.02f;
    static constexpr float s_LargestBendInPiece = MATH_PI / 90.0f;
    static constexpr uint32_t s_MostHalvings = 10;

    static bool IsFinite(const Vec3f& place) {
        return std::isfinite(place.X) && std::isfinite(place.Y) && std::isfinite(place.Z);
    }

    // A circle whose angle is added up ends further beside its start than a rounding. It is only taken as closed
    // if that is tiny beside the last piece too, so a long path with short pieces keeps all its points
    static bool EndsAtStart(const std::vector<Vec3f>& places, float size) {
        if (places.size() < 3)
            return false;

        float gap = Vec3f::Magnitude(places.back() - places.front());
        float lastPiece = Vec3f::Magnitude(places.back() - places[places.size() - 2]);

        return gap <= size * s_ClosedPart && gap <= lastPiece * s_ClosedPartOfPiece;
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
        if (isClosed && EndsAtStart(places, size))
            places.pop_back();

        return places;
    }

    struct Curve {
        Vec3f From;
        Vec3f Linear;
        Vec3f Square;
        Vec3f Cube;

        Vec3f GetOffset(float part) const { return (Linear + (Square + Cube * Vec3f(part)) * Vec3f(part)) * Vec3f(part); }
        Vec3f GetSlope(float part) const { return Linear + (Square * Vec3f(2.0f) + Cube * Vec3f(3.0f * part)) * Vec3f(part); }
    };

    // A centripetal Catmull-Rom curve. It makes no loops of its own where a short piece follows a long one
    static Curve CreateCurve(const Vec3f& before, const Vec3f& from, const Vec3f& to, const Vec3f& after) {
        float timeBefore = std::sqrt(Vec3f::Magnitude(from - before));
        float time = std::sqrt(Vec3f::Magnitude(to - from));
        float timeAfter = std::sqrt(Vec3f::Magnitude(after - to));

        Vec3f along = to - from;
        Vec3f start = along + ((from - before) * Vec3f(1.0f / timeBefore) - (to - before) * Vec3f(1.0f / (timeBefore + time))) * Vec3f(time);
        Vec3f end = along + ((after - to) * Vec3f(1.0f / timeAfter) - (after - from) * Vec3f(1.0f / (time + timeAfter))) * Vec3f(time);

        return { from, start, along * Vec3f(3.0f) - start * Vec3f(2.0f) - end, start + end - along * Vec3f(2.0f) };
    }

    static bool IsBendSmall(const Vec3f& before, const Vec3f& after) {
        static const float s_SmallestCosine = std::cos(s_LargestBendInPiece);

        return Vec3f::Dot(before, after) >= s_SmallestCosine * Vec3f::Magnitude(before) * Vec3f::Magnitude(after);
    }

    static void AddPieces(std::vector<Vec3f>& line, const Curve& curve, float start, float end, uint32_t halvings) {
        float middle = (start + end) * 0.5f;
        Vec3f firstHalf = curve.GetOffset(middle) - curve.GetOffset(start);
        Vec3f secondHalf = curve.GetOffset(end) - curve.GetOffset(middle);

        bool isStraight = IsBendSmall(curve.GetSlope(start), firstHalf) && IsBendSmall(firstHalf, secondHalf) && IsBendSmall(secondHalf, curve.GetSlope(end));
        if (isStraight || halvings == s_MostHalvings) {
            line.push_back(curve.From + curve.GetOffset(end));
            return;
        }

        AddPieces(line, curve, start, middle, halvings + 1);
        AddPieces(line, curve, middle, end, halvings + 1);
    }

    Path::Path(const std::vector<Vec3f>& points, const PathOptions& options)
        : m_Options(options) {
        if (!AreNumbers(points)) {
            LOG_ERR("[Path] A point of a path isn't a number, so the path has no points\n");
            return;
        }

        m_Points = points;
        m_Line = GetWithoutRepeats(points, options.IsClosed);
        m_PointsOnLine.resize(m_Line.size());
        std::iota(m_PointsOnLine.begin(), m_PointsOnLine.end(), 0);

        if (m_Options.IsClosed && m_Line.size() > 1)
            m_Line.push_back(m_Line.front());
        if (m_Options.IsCurved && m_Line.size() > 1)
            CurveLine();

        Measure();
    }

    void Path::CurveLine() {
        const std::vector<Vec3f> corners = std::exchange(m_Line, { m_Line.front() });
        const bool isClosed = m_Options.IsClosed;
        size_t last = corners.size() - 1;
        for (size_t i = 0; i < last; i++) {
            const Vec3f& from = corners[i];
            const Vec3f& to = corners[i + 1];

            Vec3f before = i > 0 ? corners[i - 1] : isClosed ? corners[last - 1] : from + from - to;
            Vec3f after = i + 1 < last ? corners[i + 2] : isClosed ? corners[1] : to + to - from;

            AddPieces(m_Line, CreateCurve(before, from, to, after), 0.0f, 1.0f, 0);
            m_Line.back() = to;
            if (i + 1 < m_PointsOnLine.size())
                m_PointsOnLine[i + 1] = m_Line.size() - 1;
        }
    }

    void Path::Measure() {
        m_Distances.clear();
        m_FarthestFromZero = 0.0f;

        double distance = 0.0;
        for (size_t i = 0; i < m_Line.size(); i++) {
            m_FarthestFromZero = std::fmax(m_FarthestFromZero, Vec3f::Magnitude(m_Line[i]));
            if (i > 0)
                distance += Vec3f::Magnitude(m_Line[i] - m_Line[i - 1]);

            m_Distances.push_back((float)distance);
        }
    }

    bool Path::AreNumbers(const std::vector<Vec3f>& points) {
        return std::all_of(points.begin(), points.end(), IsFinite);
    }

    // The pieces of a curve are stretched and not made again, so one that is stretched a lot in one direction shows corners.
    // What was reported stays reported, so a path that moves doesn't repeat its error in every frame
    void Path::PlaceFrom(const Path& local, const TransformComponent& world) {
        m_Points = local.m_Points;
        m_Options = local.m_Options;
        m_Line = local.m_Line;
        m_PointsOnLine = local.m_PointsOnLine;

        Quat rotation(world.Rotation);
        for (std::vector<Vec3f>* places : { &m_Points, &m_Line }) {
            for (Vec3f& place : *places)
                place = world.Translation + rotation.Rotate(place * world.Scale);
        }

        Measure();
    }

    // Of each point without repeats. Those of a closed path don't have the start a second time
    std::vector<float> Path::GetPointDistances() const {
        std::vector<float> distances;
        for (size_t place : m_PointsOnLine)
            distances.push_back(m_Distances[place]);

        return distances;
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

    // Halfway between both, but where a curve turns back at once there is no halfway
    static Vec3f GetDirectionWhereTheyMeet(const Vec3f& own, const Vec3f& neighbor) {
        return Vec3f::Dot(own, neighbor) > 0.0f ? Vec3f::Normalize(own + neighbor) : own;
    }

    Vec3f Path::GetDirection(float distance) const {
        if (!HasPointsOrReport() || m_Line.size() == 1)
            return {};

        Spot spot = FindSpot(distance);
        Vec3f own = GetPieceDirection(spot.Piece);
        if (!m_Options.IsCurved)
            return own;

        size_t last = m_Line.size() - 2;
        size_t before = spot.Piece > 0 ? spot.Piece - 1 : m_Options.IsClosed ? last : 0;
        size_t after = spot.Piece < last ? spot.Piece + 1 : m_Options.IsClosed ? 0 : last;

        Vec3f start = GetDirectionWhereTheyMeet(own, GetPieceDirection(before));
        Vec3f end = GetDirectionWhereTheyMeet(own, GetPieceDirection(after));

        return Vec3f::Normalize(start + (end - start) * Vec3f(spot.Part));
    }

    Vec3f Path::GetPieceDirection(size_t piece) const {
        return Vec3f::Normalize(m_Line[piece + 1] - m_Line[piece]);
    }

    Path::Nearby Path::FindNearestOnPiece(size_t piece, const Vec3f& place) const {
        Vec3f along = m_Line[piece + 1] - m_Line[piece], toPlace = place - m_Line[piece];
        float square = Vec3f::Dot(along, along);
        float part = square > 0.0f ? std::clamp(Vec3f::Dot(toPlace, along) / square, 0.0f, 1.0f) : 0.0f;

        Nearby found;
        found.Piece = piece;
        found.IsAtEnd = part == 1.0f;
        found.Distance = m_Distances[piece] + (m_Distances[piece + 1] - m_Distances[piece]) * part;
        found.Gap = Vec3f::Magnitude(toPlace - along * Vec3f(part));

        return found;
    }

    // The line can't come nearer to a place faster than it is long, so all that is too short to reach this gap is skipped.
    // Distances on a long path are rounded more, so a bit less is skipped there
    size_t Path::FindNextPiece(const Nearby& from, float gap) const {
        float skippedTo = from.Distance + from.Gap - gap - GetLength() * s_SameDistancePart;
        auto next = std::upper_bound(m_Distances.begin() + from.Piece + 2, m_Distances.end(), skippedTo);

        return (size_t)(next - m_Distances.begin()) - 1;
    }

    // A few pieces, spread over the path, are looked at first, so that more can be skipped
    Path::Nearby Path::FindSmallestGap(const Vec3f& place, float rounding) const {
        size_t pieces = m_Line.size() - 1;
        size_t stride = (size_t)std::sqrt((float)pieces);
        Nearby smallest = FindNearestOnPiece(0, place);
        for (size_t i = stride; i < pieces; i += stride) {
            Nearby found = FindNearestOnPiece(i, place);
            if (found.Gap < smallest.Gap)
                smallest = found;
        }

        for (size_t i = 0; i < pieces;) {
            Nearby found = FindNearestOnPiece(i, place);
            if (found.Gap < smallest.Gap)
                smallest = found;

            i = FindNextPiece(found, smallest.Gap + rounding);
        }

        return smallest;
    }

    // Of equally near places it is the first one. Their gaps differ by a rounding, which grows with the coordinates.
    // So a piece just before the best place can count as equally near, and from its end the line is followed to that place
    float Path::GetClosestDistance(const Vec3f& place) const {
        if (!HasPointsOrReport() || m_Line.size() == 1)
            return 0.0f;

        if (!IsFinite(place)) {
            ReportNumber();
            return 0.0f;
        }

        const float rounding = s_SameGapPart * (m_FarthestFromZero + Vec3f::Magnitude(place));
        Nearby first = FindSmallestGap(place, rounding);
        const float equallyNear = first.Gap + rounding;
        for (size_t i = 0; i < first.Piece;) {
            Nearby found = FindNearestOnPiece(i, place);
            if (found.Gap <= equallyNear)
                first = found;

            i = FindNextPiece(found, equallyNear + rounding);
        }

        while (first.IsAtEnd && first.Piece + 2 < m_Line.size()) {
            Nearby next = FindNearestOnPiece(first.Piece + 1, place);
            if (next.Gap >= first.Gap)
                break;

            first = next;
        }

        return first.Distance;
    }
}
