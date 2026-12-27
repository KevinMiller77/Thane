#include "DistanceField.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Thane {
    using namespace DistanceField;

    static float GetSquaredDistance(const Line& line, const Vec2f& point) {
        float dx = line.End.X - line.Start.X, dy = line.End.Y - line.Start.Y;
        float px = point.X - line.Start.X, py = point.Y - line.Start.Y;

        float squaredLength = dx * dx + dy * dy;
        float t = squaredLength > 0.0f ? std::clamp((px * dx + py * dy) / squaredLength, 0.0f, 1.0f) : 0.0f;
        float x = px - dx * t, y = py - dy * t;

        return x * x + y * y;
    }

    // The pixels whose centers lie between two places, as the first one and the one after the last.
    static std::pair<int, int> FindPixelsBetween(float from, float to, int count) {
        return { std::clamp((int)std::ceil(from - 0.5f), 0, count), std::clamp((int)std::floor(to - 0.5f) + 1, 0, count) };
    }

    // Further away than the padding all pixels are the same, so each line only looks at those around it.
    static std::vector<float> FindSquaredDistances(const std::vector<Line>& outline, int width, int height, int padding) {
        std::vector<float> distances((size_t)width * height, (float)(padding * padding));

        for (const Line& line : outline) {
            auto [left, right] = FindPixelsBetween(std::min(line.Start.X, line.End.X) - padding, std::max(line.Start.X, line.End.X) + padding, width);
            auto [top, bottom] = FindPixelsBetween(std::min(line.Start.Y, line.End.Y) - padding, std::max(line.Start.Y, line.End.Y) + padding, height);

            for (int y = top; y < bottom; y++) {
                float* row = distances.data() + y * width;
                for (int x = left; x < right; x++)
                    row[x] = std::min(row[x], GetSquaredDistance(line, { x + 0.5f, y + 0.5f }));
            }
        }

        return distances;
    }

    // How often the outline goes around each pixel, as the change from the pixel to the left of it. 0 is outside.
    static std::vector<int> FindWindingChanges(const std::vector<Line>& outline, int width, int height) {
        std::vector<int> changes((size_t)width * height, 0);

        for (const Line& line : outline) {
            float dx = line.End.X - line.Start.X, dy = line.End.Y - line.Start.Y;
            auto [top, bottom] = FindPixelsBetween(std::min(line.Start.Y, line.End.Y), std::max(line.Start.Y, line.End.Y), height);

            for (int y = top; y < bottom; y++) {
                float middle = y + 0.5f;
                bool crosses = (line.Start.Y <= middle) != (line.End.Y <= middle);
                if (!crosses)
                    continue;

                float crossing = line.Start.X + (middle - line.Start.Y) / dy * dx;
                int firstBehind = std::max((int)std::floor(crossing - 0.5f) + 1, 0);
                if (firstBehind < width)
                    changes[y * width + firstBehind] += dy > 0.0f ? 1 : -1;
            }
        }

        return changes;
    }

    // One byte for each pixel, top row first: 128 on the outline, more inside, less outside, 0 and 255 from the padding on. A pixel is inside if the outline goes around it.
    std::vector<uint8_t> DistanceField::Draw(const std::vector<Line>& outline, int width, int height, int padding) {
        constexpr float OnEdge = 128.0f;

        std::vector<float> distances = FindSquaredDistances(outline, width, height, padding);
        std::vector<int> windingChanges = FindWindingChanges(outline, width, height);

        std::vector<uint8_t> pixels;
        pixels.reserve(distances.size());

        for (int y = 0; y < height; y++) {
            int winding = 0;
            for (int x = 0; x < width; x++) {
                int pixel = y * width + x;
                winding += windingChanges[pixel];

                float distance = std::sqrt(distances[pixel]) * (winding != 0 ? 1.0f : -1.0f);
                pixels.push_back((uint8_t)std::clamp(OnEdge + distance * OnEdge / padding, 0.0f, 255.0f));
            }
        }

        return pixels;
    }
}
