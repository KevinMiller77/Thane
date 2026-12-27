#include "RowOrColumn.h"

#include <algorithm>

#include "ShareRoom.h"

namespace Thane {
    float RowOrColumn::AddLengths(const std::vector<Vec2f>& sizes) const {
        float length = GetGaps(sizes.size());
        for (const Vec2f& size : sizes)
            length += size[m_Along];

        return length;
    }

    // First those with a size of their own, each in what the ones before it leave. Then the others share the rest
    std::vector<Vec2f> RowOrColumn::FindSizes(const std::vector<Widget*>& children, const Vec2f& room) const {
        std::vector<Vec2f> sizes(children.size());
        std::vector<size_t> filling;
        std::vector<RoomShare> shares;

        Vec2f roomLeft = room;
        roomLeft[m_Along] -= GetGaps(children.size());

        for (size_t i = 0; i < children.size(); i++) {
            const Widget& child = *children[i];
            const Size wanted = GetUsableSize(child, m_Along);
            if (wanted.Kind == SizeKind::Fill) {
                filling.push_back(i);
                shares.push_back({ wanted.Amount, GetSmallest(child, m_Along), GetLargest(child, m_Along) });
                continue;
            }

            sizes[i] = MeasureChild(child, { std::max(roomLeft.X, 0.0f), std::max(roomLeft.Y, 0.0f) });
            roomLeft[m_Along] -= sizes[i][m_Along];
        }

        ShareRoom(shares, roomLeft[m_Along]);
        for (size_t i = 0; i < filling.size(); i++) {
            roomLeft[m_Along] = shares[i].Size;
            sizes[filling[i]] = MeasureChild(*children[filling[i]], roomLeft);
        }

        return sizes;
    }

    Vec2f RowOrColumn::GetContentSize(const Vec2f& room) const {
        const std::vector<Vec2f> sizes = FindSizes(GetShownChildren(), GetRoomInside(room));

        Vec2f content;
        content[m_Along] = AddLengths(sizes);
        for (const Vec2f& size : sizes)
            content[m_Across] = std::max(content[m_Across], size[m_Across]);

        return content + Padding * 2.0f;
    }

    void RowOrColumn::PlaceChildren(const AABB2D& box) {
        const AABB2D inside = GetBoxInside(box);
        const Vec2f room = inside.Max - inside.Min;

        const std::vector<Widget*> children = GetShownChildren();
        const std::vector<Vec2f> sizes = FindSizes(children, room);

        const float unused = room[m_Along] - AddLengths(sizes);
        const float shared = std::max(unused, 0.0f);

        Vec2f start;
        float gap = Gap;
        switch (Spread) {
            case Thane::Spread::Start:   break;
            case Thane::Spread::Center:  start[m_Along] = unused * 0.5f; break;
            case Thane::Spread::End:     start[m_Along] = unused; break;
            case Thane::Spread::Between: gap += children.size() > 1 ? shared / (float)(children.size() - 1) : 0.0f; break;
            case Thane::Spread::Evenly:  start[m_Along] = shared / (float)(children.size() + 1); gap += start[m_Along]; break;
        }

        for (size_t i = 0; i < children.size(); i++) {
            const Vec2f& size = sizes[i];
            start[m_Across] = (room[m_Across] - size[m_Across]) * (float)Align * 0.5f;

            const Vec2f corner = { inside.Min.X + start.X, inside.Max.Y - start.Y - size.Y };
            PlaceChild(*children[i], { corner, corner + size });

            start[m_Along] += size[m_Along] + gap;
        }
    }
}
