#include "Picture.h"

#include <algorithm>
#include <cmath>

#include <Graphics/Renderer2D.h>

namespace Thane {
    // In ticks, so that another speed goes on from the frame that is seen. Another flipbook starts from its first frame
    void Picture::OnUpdate(float seconds) {
        const Ref<Thane::Flipbook>& wanted = Flipbook.Get().Get();
        const Ref<Thane::Flipbook> flipbook = wanted && !wanted->CouldNotBeLoaded() ? wanted : nullptr;

        const bool isAnother = flipbook != m_Playing;
        m_Playing = flipbook;
        if (isAnother)
            Restart();
        else if (m_Playing && m_Playing->GetFrameCount() > 0)
            MoveOn(seconds * FramesPerSecond);

        if (m_Playing && (isAnother || m_Playing->GetVersion() != m_MeasuredVersion))
            MeasureFlipbook();
    }

    // A speed that isn't a number stops it only until the speed is one again
    void Picture::MoveOn(float ticks) {
        const float count = (float)m_Playing->GetTickCount();
        const float moved = m_Ticks + ticks;
        if (!std::isfinite(moved))
            return;

        m_Ticks = Loops ? std::fmod(moved, count) : std::clamp(moved, 0.0f, count);
        if (m_Ticks < 0.0f)
            m_Ticks += count;
    }

    uint32_t Picture::GetShownFrame() const {
        return m_Playing->GetFrameIndexAt((int64_t)m_Ticks, Loops);
    }

    Ref<Thane::Sprite> Picture::GetShownSprite() const {
        if (!m_Playing)
            return Sprite.Get().Get();

        return m_Playing->GetFrameCount() > 0 ? m_Playing->GetSprite(GetShownFrame()) : nullptr;
    }

    // A frame made from a plain texture has no sprite
    Ref<Texture2D> Picture::GetShownTexture() const {
        const bool isPlaying = m_Playing && m_Playing->GetFrameCount() > 0;
        return isPlaying ? m_Playing->GetTexture(GetShownFrame()) : nullptr;
    }

    static AABB2D FindBoxFromPivot(const Sprite& sprite) {
        const Vec2f pivot = sprite.GetPivot();
        return { Vec2f() - pivot, sprite.GetSizeInPixels() - pivot };
    }

    // A plain texture has its pivot in the middle, as a sprite has at first
    static AABB2D FindBoxFromPivot(const Flipbook& flipbook, uint32_t frame) {
        if (const Ref<Sprite>& sprite = flipbook.GetSprite(frame))
            return FindBoxFromPivot(*sprite);

        const Ref<Texture2D>& texture = flipbook.GetTexture(frame);
        const Vec2f half = texture ? Vec2f((float)texture->GetWidth(), (float)texture->GetHeight()) * 0.5f : Vec2f();

        return { Vec2f() - half, half };
    }

    // All frames fit in, so that it doesn't grow or jump while it plays. Kept, because this asks for every picture, and a wrong tile is an error each time
    void Picture::MeasureFlipbook() {
        m_MeasuredVersion = m_Playing->GetVersion();
        m_WholeFlipbook = AABB2D();
        for (uint32_t i = 0; i < m_Playing->GetFrameCount(); i++) {
            const AABB2D frame = FindBoxFromPivot(*m_Playing, i);
            m_WholeFlipbook = i == 0 ? frame : m_WholeFlipbook.GetUnion(frame);
        }
    }

    // In pixels from the pivot
    AABB2D Picture::FindWholePicture() const {
        if (m_Playing)
            return m_WholeFlipbook;

        const Ref<Thane::Sprite>& sprite = Sprite.Get().Get();
        return sprite ? FindBoxFromPivot(*sprite) : AABB2D();
    }

    // A border says how the picture gets larger, so its shape needn't be kept
    bool Picture::FillsItsBox() const {
        const Ref<Thane::Sprite> sprite = m_Playing && m_Playing->GetFrameCount() > 0 ? m_Playing->GetSprite(0) : GetShownSprite();
        return Stretches || (sprite && sprite->GetBorder() != SpriteBorder());
    }

    // With only one side given, the other follows. Its own smallest and largest sizes count, but not the room its parent happens to have
    float Picture::FindScale(const Vec2f& pixels, const Vec2f& room) const {
        const bool isWidthGiven = HasRoomToFill(X), isHeightGiven = HasRoomToFill(Y);
        float scale = std::max(PixelSize, 0.0f);
        if (isWidthGiven != isHeightGiven)
            scale = isWidthGiven ? room.X / pixels.X : room.Y / pixels.Y;

        const Vec2f padding = GetPadding() * 2.0f;
        for (int axis : { X, Y }) {
            if (!HasRoomToFill(axis))
                scale = std::max(scale, (GetSmallest(*this, axis) - padding[axis]) / pixels[axis]);
        }
        for (int axis : { X, Y }) {
            if (!HasRoomToFill(axis))
                scale = std::min(scale, std::max(GetLargest(*this, axis) - padding[axis], 0.0f) / pixels[axis]);
        }

        return scale;
    }

    Vec2f Picture::GetContentSize(const Vec2f& room) const {
        const Vec2f children = Widget::GetContentSize(room);
        const Vec2f pixels = FindWholePicture().GetSize();
        const bool keepsShape = pixels.X > 0.0f && pixels.Y > 0.0f && !FillsItsBox();
        const Vec2f size = pixels * (keepsShape ? FindScale(pixels, room) : std::max(PixelSize, 0.0f));

        return { std::max(children.X, size.X), std::max(children.Y, size.Y) };
    }

    // Where the frame that is shown lies, when the whole picture is as large as the box allows
    AABB2D Picture::FindPictureBox(const AABB2D& box) const {
        const AABB2D whole = FindWholePicture();
        const Vec2f pixels = whole.GetSize(), room = box.GetSize();
        if (pixels.X <= 0.0f || pixels.Y <= 0.0f)
            return box;

        Vec2f scale = { room.X / pixels.X, room.Y / pixels.Y };
        if (!FillsItsBox())
            scale = Vec2f(std::min(scale.X, scale.Y));

        const AABB2D area = PlaceInBox(box, pixels * scale, Place::Center);
        const AABB2D frame = m_Playing ? FindBoxFromPivot(*m_Playing, GetShownFrame()) : whole;

        return { area.Min + (frame.Min - whole.Min) * scale, area.Min + (frame.Max - whole.Min) * scale };
    }

    void Picture::OnDraw(const AABB2D& box) {
        const AABB2D area = MoveToRealPixels(FindPictureBox(box));
        const Vec2f size = area.GetSize();
        const Vec4f color = Color.Get() * GetLook().Fill.Color.value_or(Vec4f(1.0f));

        if (const Ref<Thane::Sprite> sprite = GetShownSprite())
            Renderer2D::DrawSprite(sprite, area, { color, PixelSize });
        else if (const Ref<Texture2D> texture = GetShownTexture())
            Renderer2D::DrawQuad((area.Min + area.Max) * 0.5f, { size.X, size.Y, 1.0f }, Vec3f(), texture, 1.0f, color);
    }
}
