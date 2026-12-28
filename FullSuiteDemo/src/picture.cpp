#include <picture.h>

#include <places.h>

using namespace Thane;

namespace Demo {
    static constexpr uint32_t Width = 640;
    static constexpr uint32_t Height = 360;

    static Ref<Framebuffer> MakeTarget() {
        FramebufferSpecification target;
        target.Width = Width;
        target.Height = Height;
        target.Attachments = { FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::RED_INT, FramebufferTextureFormat::Depth };

        return Framebuffer::Create(target);
    }

    void Picture::DrawScene() {
        if (!m_Target)
            m_Target = MakeTarget();

        Scene* scene = Scenes::GetCurrent();
        const Entity camera = scene->GetMainCamera();
        const Vec2f window = scene->GetViewportSize();
        const float height = camera.GetComponent<CameraComponent>().Camera.GetOrthographicSize();
        m_Middle = GetPlace(camera);
        m_ViewSize = { height * window.X / window.Y, height };

        scene->BeginScene(RenderPass::Create({ m_Target }));
        scene->Render();
        scene->EndScene();
    }

    int Picture::GetPixel(const Vec2f& place) const {
        const Vec2f part = (place - m_Middle) / m_ViewSize + Vec2f(0.5f, 0.5f);
        return m_Target->ReadPixel(1, static_cast<int>(part.X * Width), static_cast<int>(part.Y * Height));
    }

    // Asks at every pixel between the two places
    int Picture::CountSeen(const std::string& name, const Vec2f& from, const Vec2f& to) const {
        const int wanted = static_cast<int>(FindByName(name).GetID());
        const float pixel = m_ViewSize.Y / Height;

        int count = 0;
        for (float y = from.Y; y <= to.Y; y += pixel)
            for (float x = from.X; x <= to.X; x += pixel)
                count += GetPixel({ x, y }) == wanted ? 1 : 0;

        return count;
    }

    TintedPicture::TintedPicture(const Vec4f& color, const Ref<Material>& effect) : m_Target(MakeTarget()), m_Effect(effect) {
        m_Scene = CreateRef<Scene>(RenderPassSpecification { m_Target });
        m_Scene->CreateEntity("Camera").AddComponent<CameraComponent>();

        Entity all = m_Scene->CreateEntity("All");
        all.AddComponent<SpriteRendererComponent>(color);
        all.GetComponent<TransformComponent>().Scale = { 100.0f, 100.0f, 1.0f };
        m_Scene->OnViewportResize(Width, Height);
    }

    void TintedPicture::Draw(bool withEffect) {
        if (withEffect)
            m_Scene->AddPostEffect(m_Effect);
        else
            m_Scene->RemovePostEffect(m_Effect);

        m_Scene->OnDrawRuntime();
    }

    // On Windows a framebuffer gives back whole numbers only
    bool TintedPicture::CanReadColor() {
#ifdef THN_PLATFORM_MACOS
        return true;
#else
        return false;
#endif
    }

    Vec4f TintedPicture::ReadColor() const {
        const uint32_t pixel = static_cast<uint32_t>(m_Target->ReadPixel(0, Width / 2, Height / 2));
        const auto part = [pixel](int shift) { return static_cast<float>((pixel >> shift) & 0xff) / 255.0f; };
        return { part(16), part(8), part(0), part(24) };
    }
}
