#include "ShapeGrid2D.h"

#include <algorithm>
#include <cmath>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( CollisionCellSize );

    LogStr( NotAboveZero, " must be a number above 0" );

    static constexpr float s_FarthestCell = 1e6f;
    static constexpr uint64_t s_MostCellsPerShape = 64;

    float ShapeGrid2D::s_CellSize = ShapeGrid2D::UsualCellSize;

    std::vector<std::string> ShapeGrid2D::FindProblems(float cellSize) {
        if (std::isfinite(cellSize) && cellSize > 0.0f)
            return {};

        return { Str::CollisionCellSize + std::string(LogStr::NotAboveZero) };
    }

    // Counts for the scenes that are made from now on
    bool ShapeGrid2D::UseCellSize(float cellSize) {
        const std::vector<std::string> problems = FindProblems(cellSize);
        for (const std::string& problem : problems)
            LOG_ERR("[Physics] The size %g isn't used. %s\n", cellSize, problem.c_str());

        if (problems.empty())
            s_CellSize = cellSize;

        return problems.empty();
    }

    int32_t ShapeGrid2D::GetCell(float position) const {
        return (int32_t)std::clamp(std::floor(position / m_CellSize), -s_FarthestCell, s_FarthestCell);
    }

    ShapeGrid2D::CellRange ShapeGrid2D::GetCells(const AABB2D& bounds) const {
        return { GetCell(bounds.Min.X), GetCell(bounds.Min.Y), GetCell(bounds.Max.X), GetCell(bounds.Max.Y) };
    }

    void ShapeGrid2D::Insert(uint32_t id, const AABB2D& bounds) {
        CellRange cells = GetCells(bounds);
        if (cells.GetCount() > s_MostCellsPerShape) {
            m_Large.insert(id);
            return;
        }

        for (int32_t y = cells.Bottom; y <= cells.Top; y++) {
            for (int32_t x = cells.Left; x <= cells.Right; x++)
                m_Cells[GetKey(x, y)].push_back(id);
        }
    }

    void ShapeGrid2D::Remove(uint32_t id, const AABB2D& bounds) {
        if (m_Large.erase(id) > 0)
            return;

        CellRange cells = GetCells(bounds);
        for (int32_t y = cells.Bottom; y <= cells.Top; y++) {
            for (int32_t x = cells.Left; x <= cells.Right; x++) {
                auto cell = m_Cells.find(GetKey(x, y));
                if (cell == m_Cells.end())
                    continue;

                std::vector<uint32_t>& ids = cell->second;
                ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
                if (ids.empty())
                    m_Cells.erase(cell);
            }
        }
    }

    void ShapeGrid2D::Move(uint32_t id, const AABB2D& from, const AABB2D& to) {
        if (GetCells(from) == GetCells(to))
            return;

        Remove(id, from);
        Insert(id, to);
    }

    std::vector<uint32_t> ShapeGrid2D::FindNear(const AABB2D& bounds) const {
        std::vector<uint32_t> found(m_Large.begin(), m_Large.end());

        CellRange cells = GetCells(bounds);
        if (cells.GetCount() > m_Cells.size()) {
            for (const auto& [key, ids] : m_Cells) {
                if (cells.Contains(int32_t(key >> 32), int32_t(uint32_t(key))))
                    found.insert(found.end(), ids.begin(), ids.end());
            }
        } else {
            for (int32_t y = cells.Bottom; y <= cells.Top; y++) {
                for (int32_t x = cells.Left; x <= cells.Right; x++) {
                    auto cell = m_Cells.find(GetKey(x, y));
                    if (cell != m_Cells.end())
                        found.insert(found.end(), cell->second.begin(), cell->second.end());
                }
            }
        }

        std::sort(found.begin(), found.end());
        found.erase(std::unique(found.begin(), found.end()), found.end());

        return found;
    }
}
