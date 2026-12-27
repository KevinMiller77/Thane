#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <entt/entt.hpp>
#include <Graphics/EditorCamera.h>

#include <Graphics/Framebuffer.h>
#include <Graphics/RenderPass.h>

#include <Asset/AssetRef.h>
#include <Core/FixedSteps.h>
#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Motion/EntitySpeeds.h>
#include <Motion/FieldAnimations.h>
#include <Motion/SpeedChanges.h>
#include <Motion/TimedCalls.h>
#include <UI/ScreenList.h>
#include <Utils/UsedNames.h>


namespace Thane{
    class Dialogue;
    class Entity;
    class EntityMoves;
    class Material;
    class PhysicsWorld2D;
    class NativeScript;
    class RememberedEntities;
    class Talk;
    struct CameraComponent;
    struct SoundPlayerComponent;
    struct TalkOptions;

    
    class Scene
    {
    public:
        static constexpr char DefaultName[] = "Scene";

        Scene(RenderPassSpecification sceneRenderSpec);
        ~Scene();

        Entity CreateEntity(const std::string& name = std::string());

        // T(Entity, args...) derives from Entity. Defined in Entity.h
        template<typename T, typename... Args>
        T CreateEntity(const std::string& name, Args&&... args);

        // Also removes its children. Safe to call from a script, even on its own entity
        void RemoveEntity(const Entity entity);
        Entity FindEntity(const GUID& id);
        Entity FindEntity(const std::string& name);
        Entity FindPersistent(const std::string& name);

        const std::string& GetName() const { return m_Name; }
        void SetName(const std::string& name) { m_Name = name; }

        Entity GetMainCamera();
        void SetMainCamera(Entity entity);

        // Scripts and sounds added while playing start on the next update
        void OnPlay();

        void SetPaused(bool isPaused);
        bool IsPaused() const { return m_IsPaused; }
        double GetSecondsPlayed() const { return m_SecondsPlayed; }

        TimeHandle ChangeSpeed(float speed, const SpeedOptions& options = {});
        float GetSpeed() const { return m_Speeds.GetSpeed(); }

        TimeHandle After(float seconds, const OwnedFunction<void()>& function, const AfterOptions& options = {});
        TimeHandle Every(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options = {});
        TimeHandle Animate(const OwnedFunction<void(float)>& function, const AnimateOptions& options);

        template<typename Component, typename T>
        TimeHandle AnimateValue(const Entity& entity, T Component::* field, const std::type_identity_t<T>& to, const AnimateValueOptions<std::type_identity_t<T>>& options)
        {
            return m_IsLeft ? TimeHandle() : m_TimedCalls.AnimateValue(entity, field, to, options);
        }

        TimeHandle MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options);
        TimeHandle MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options);
        TimeHandle Follow(const Entity& entity, const Entity& target, const FollowOptions& options);

        Sequence StartSequence(const SequenceOptions& options = {});

        Screen& AddScreen(const std::string& name = {}) { return m_Screens.Add(name); }

        Talk StartDialogue(const std::string& name);
        Talk StartDialogue(const std::string& name, const TalkOptions& options);
        Talk StartDialogue(const Ref<Dialogue>& dialogue);
        Talk StartDialogue(const Ref<Dialogue>& dialogue, const TalkOptions& options);

        void OnFixedUpdateRuntime(float dt);
        void OnUpdateRuntime(float appSeconds);
        void OnDrawRuntime();
        void UpdateScriptsAndAnimators(float appSeconds);
        void OnUpdateEditor(float ts, EditorCamera& camera);

        void BeginScene(const Ref<RenderPass>& target, entt::entity mainCamera = entt::null);
        void BeginScene(const Ref<RenderPass>& target, Camera& camera, Mat4f transform);
        void BeginScene(const Ref<RenderPass>& target, Mat4f viewProj);

        void Render(bool screenOverlay = false);

        void EndScene();

        void SubmitEntity(Entity entity, const Mat4f& modelMat = Mat4f(1.0f));

        void OnStop();
        void OnViewportResize(uint32_t width, uint32_t height);
        Vec2f GetViewportSize() { return Vec2f((float)m_ViewportWidth, (float)m_ViewportHeight); }

        template <typename T>
        inline entt::basic_view<entt::entity, entt::exclude_t<>, T> GetView() { return m_Registry.view<T>(); }

        PhysicsWorld2D& GetPhysics() { return *m_Physics; }

        Ref<Framebuffer> GetFrameBuffer() { return m_RenderPass->GetSpecification().TargetFramebuffer; }

        void SetClearColor(const Vec4f& color);

        void AddPostEffect(const AssetRef<Material>& effect);
        void RemovePostEffect(const Ref<Material>& effect);

    THANE_INTERNAL:
        float GetFixedAlpha() const;
        const Ref<FieldAnimations>& GetFieldAnimations() const { return m_FieldAnimations; }
        EntityMoves& GetEntityMoves() { return *m_EntityMoves; }
        const EntitySpeeds& GetEntitySpeeds() const { return m_EntitySpeeds; }
        ScreenList& GetScreens() { return m_Screens; }

    private:
        using ScriptsByStart = std::map<uint64_t, NativeScript*>;

        enum class QueuedKind { Sprite, TileLayer, Text };

        struct QueuedDraw {
            int Layer;
            float SortY;

            entt::entity Source;
            Mat4f Model;

            QueuedKind Kind;
            int TileLayer;
        };

        template<typename Signature>
        bool IsGivenWhileLeaving(const OwnedFunction<Signature>& function) const { return m_IsLeft && !function; }

        void AddFrame(float ts, float step, uint32 maxSteps);
        void BeginSpeeds(bool countsSteps);
        bool RunNextStep();
        void WarnTooFastForPhysics(bool isTooFast, uint32 maxSteps);
        void WarnThatStepsIgnoreSpeed();

        void UpdateScreens(float appSeconds);
        void WarnThatScreensAreNotShown();

        std::vector<Entity> RememberEntities(const std::string& name);
        void StoreEntities();
        void EndTalks();

        Entity CreateEntityAt(entt::entity handle, const std::string& name);
        void DestroyEntityTree(Entity entity);
        void DestroyChildren(Entity parent);

        std::vector<NativeScript*> GetRunningScripts(Entity entity);
        void StartNewScripts();
        void RunScripts(const std::vector<NativeScript*>& scripts, const std::function<void(NativeScript&)>& run);
        void UpdateScripts(const ScriptsByStart& scripts, const std::function<void(NativeScript&)>& update);
        void RunFixedUpdate(NativeScript& script, float dt);
        void RunUpdate(NativeScript& script, float appSeconds);
        void ListUpdates(NativeScript& script);
        void EndScripts();
        void DestroyScripts(entt::entity entity);
        void OnScriptsAdded(entt::registry& registry, entt::entity entity);
        void OnScriptsRemoved(entt::registry& registry, entt::entity entity);

        void StartNewSounds();
        void GiveSpeedToSound(entt::entity entity, SoundPlayerComponent& sound);
        void OnSoundRemoved(entt::registry& registry, entt::entity entity);

        void MatchWindowSize();
        void FitToViewport(CameraComponent& camera);
        void UpdateCameras(float appSeconds);
        void PlaceMainCamera();
        void WarnWithoutCamera();
        void OnCameraAdded(entt::registry& registry, entt::entity entity);
        void OnCameraRemoved(entt::registry& registry, entt::entity entity);

        float SpriteSortY(Entity entity, const Mat4f& modelMat);
        void FlushDrawQueue();
        void DrawSprite(Entity entity, const Mat4f& modelMat);
        void DrawText(Entity entity, const Mat4f& modelMat);
        void DrawTileMapLayer(Entity entity, const Mat4f& modelMat, size_t layerIndex);

        void DrawColliderOutlines();

        void RenderScreenOverlay();
        void PreparePostPasses();
        void RenderPostEffects();

        void UpdateAnimators(float appSeconds);
        void ShowAnimatedSprites();

        std::vector<QueuedDraw> m_DrawQueue;

        entt::registry m_Registry;
        UsedNames m_RootNames;
        Scope<PhysicsWorld2D> m_Physics;
        Scope<RememberedEntities> m_Remembered;

        bool m_Playing = false;
        bool m_IsLeft = false;
        bool m_IsPaused = false;
        double m_SecondsPlayed = 0.0;
        FixedSteps m_Steps;

        SpeedChanges m_Speeds;
        float m_FrameSpeed = 1.0f;
        EntitySpeeds m_EntitySpeeds;
        Ref<FieldAnimations> m_FieldAnimations = CreateRef<FieldAnimations>();
        TimedCalls m_TimedCalls;
        Scope<EntityMoves> m_EntityMoves;

        uint32 m_FramesTooFast = 0;
        bool m_HasWarnedAboutSpeed = false;
        bool m_HasWarnedAboutLayerSteps = false;

        ScreenList m_Screens;
        bool m_HasWarnedAboutScreens = false;

        bool m_HasNewScripts = false;
        uint64_t m_LastStartOrder = 0;
        ScriptsByStart m_ScriptsWithUpdate;
        ScriptsByStart m_ScriptsWithFixedUpdate;
        uint32_t m_UpdateChanges = 0;

        uint32_t m_ScriptDepth = 0;
        // Kept until no script is running, because one may have removed itself
        std::vector<Scope<NativeScript>> m_DestroyedScripts;

        std::string m_Name = DefaultName;

        uint32_t m_ViewportWidth = 0;
        uint32_t m_ViewportHeight = 0;

        std::vector<entt::entity> m_CamerasByAge;
        entt::entity m_MainCamera = entt::null;
        Mat4f m_MainCameraTransform = Mat4f(1.0f);
        bool m_HasWarnedAboutCamera = false;

        Ref<RenderPass> m_RenderPass = nullptr;

        std::vector<AssetRef<Material>> m_PostEffects;
        Ref<RenderPass> m_PostPasses[2];
    
        friend class Entity;
        friend struct NativeScriptComponent;
        friend class PhysicsWorld2D;
        friend class RememberedEntities;
        friend class Scenes;
        friend class SceneSerializer;
        friend class NativeScript;
        friend class RunningScript;
        friend class ScriptOwners;
    };
}