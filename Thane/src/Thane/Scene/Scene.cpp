
#include "Scene.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <Core/Application.h>
#include <Core/AppSteps.h>
#include <Debugging/Instrumentor.h>
#include <Debugging/PathOutlines.h>
#include <Debugging/ShapeOutlines.h>
#include <Dialogue/Dialogues.h>
#include <Dialogue/RunningTalk.h>
#include <Events/EventListener.h>
#include <Graphics/Renderer.h>
#include <Graphics/Renderer2D.h>
#include <Motion/EntityMoves.h>
#include <Motion/PathComponent.h>
#include <Motion/SequenceTask.h>
#include <Physics/PhysicsWorld2D.h>
#include <Scene/Components.h>
#include <Scene/Entity.h>
#include <Scene/RememberedEntities.h>
#include <Scene/RunningScript.h>
#include <Utils/StringOps.h>

namespace Thane {
	LogStr( Below,         "below " );
	LogStr( WithoutParent, "without a parent" );

	static TransformComponent WorldTransform(Entity entity, const Mat4f& modelMat)
	{
		TransformComponent world = entity.GetScene()->GetPhysics().GetDrawnLocal(entity);
		if (entity.HasComponent<RootEntityComponent>())
			return world;

		world.SetTransformation(modelMat * world.GetTransformation());

		return world;
	}

	enum class QueuedKind { Sprite, TileLayer, Text };

	struct Scene::QueuedDraw
	{
		int Layer;
		float SortY;

		entt::entity Source;
		TransformComponent World;

		QueuedKind Kind;
		int TileLayer;
	};

	struct SpriteBox
	{
		Vec3f Center;
		Vec3f Size;
	};

	struct CellRange
	{
		uint32_t Left, Right;
		uint32_t Top, Bottom;
	};

    Scene::Scene(RenderPassSpecification spec)
		: m_Physics(CreateScope<PhysicsWorld2D>(*this)), m_EntityMoves(CreateScope<EntityMoves>())
    {
		m_RenderPass = RenderPass::Create(spec);
		m_Registry.on_construct<NativeScriptComponent>().connect<&Scene::OnScriptsAdded>(*this);
		m_Registry.on_destroy<NativeScriptComponent>().connect<&Scene::OnScriptsRemoved>(*this);
		m_Registry.on_construct<CameraComponent>().connect<&Scene::OnCameraAdded>(*this);
		m_Registry.on_destroy<CameraComponent>().connect<&Scene::OnCameraRemoved>(*this);
		m_Registry.on_destroy<SoundPlayerComponent>().connect<&Scene::OnSoundRemoved>(*this);
		m_Registry.on_construct<PathComponent>().connect<&PathComponent::OnAdded>(*this);
    }

    Scene::~Scene()
    {
		if (IsPlaying())
			Scene::OnStop();
		else
			EndTalks();
    }

    Entity Scene::CreateEntity(const std::string& name)
    {
        return CreateEntityAt(m_Registry.create(), name);
    }

    Entity Scene::CreateEntityAt(entt::entity handle, const std::string& name)
    {
        Entity entity = Entity(handle, this);
		entity.AddComponent<TransformComponent>();
		entity.AddComponent<RootEntityComponent>();
		entity.AddComponent<IdentityComponent>();
		entity.SetName(name);

		return entity;
    }

	Entity Scene::FindEntity(const GUID& id)
	{
		auto identities = m_Registry.view<IdentityComponent>();
		for (auto entity : identities)
		{
			if (identities.get<IdentityComponent>(entity).ID == id)
				return { entity, this };
		}

		return {};
	}

	Entity Scene::FindEntity(const std::string& name)
	{
		Entity found;
		auto identities = m_Registry.view<IdentityComponent>();
		for (auto handle = identities.rbegin(); handle != identities.rend(); ++handle)
		{
			Entity entity(*handle, this);
			if (entity.GetName() != name)
				continue;

			if (found)
			{
				Entity parent = found.GetParent();
				std::string place = parent ? LogStr::Below + parent.GetName() : LogStr::WithoutParent;
				LOG_WRN("[Scene] There are several entities named %s. This gives one of them, the one %s. Give the others another name\n", name.c_str(), place.c_str());
				return found;
			}
			found = entity;
		}

		if (found)
			return found;

		std::vector<std::string> names;
		for (auto entity : identities)
			names.push_back(identities.get<IdentityComponent>(entity).Name);

		if (names.empty())
			LOG_ERR("[Scene] There is no entity named %s, because the scene is empty\n", name.c_str());
		else
			LOG_ERR("[Scene] There is no entity named %s. Did you mean %s?\n", name.c_str(), FindClosest(name, names).c_str());

		return {};
	}

	// Its persistent name counts before the entity's own. With two of the same it is one of them
	Entity Scene::FindPersistent(const std::string& name)
	{
		Entity sameEntityName;
		auto persistent = m_Registry.view<PersistentComponent>();
		for (auto handle = persistent.rbegin(); handle != persistent.rend(); ++handle)
		{
			Entity entity(*handle, this);
			const std::string& persistentName = entity.GetComponent<PersistentComponent>().Name;
			if (!persistentName.empty() && persistentName == name)
				return entity;
			if (persistentName.empty() && !sameEntityName && entity.GetName() == name)
				sameEntityName = entity;
		}

		return sameEntityName;
	}

	Entity Scene::GetMainCamera()
	{
		return { m_MainCamera, this };
	}

	void Scene::SetMainCamera(Entity entity)
	{
		if (!entity.IsValid())
		{
			LOG_ERR("[Scene] The main camera stays as it is, because the new one is empty or was removed\n");
			return;
		}

		if (entity.GetScene() != this)
		{
			LOG_ERR("[Scene] %s can't be the main camera, because it is in another scene\n", entity.GetName().c_str());
			return;
		}

		if (!entity.HasComponent<CameraComponent>())
		{
			LOG_ERR("[Scene] %s can't be the main camera, because it has no CameraComponent\n", entity.GetName().c_str());
			return;
		}

		m_MainCamera = entity;
	}

	void Scene::OnCameraAdded(entt::registry& registry, entt::entity entity)
	{
		m_CamerasByAge.push_back(entity);
		if (m_MainCamera == entt::null)
			m_MainCamera = entity;
	}

	void Scene::OnCameraRemoved(entt::registry& registry, entt::entity entity)
	{
		m_CamerasByAge.erase(std::find(m_CamerasByAge.begin(), m_CamerasByAge.end(), entity));
		if (m_MainCamera == entity)
			m_MainCamera = m_CamerasByAge.empty() ? entt::entity(entt::null) : m_CamerasByAge.front();
	}

	void Scene::OnPlay()
	{
		m_Stage = Stage::Playing;
		m_HasNewScripts = true;
		m_Physics->Reset();
		if (m_Remembered)
			m_Remembered->EndBuilding();

		StartNewScripts();
		m_EntitySpeeds.BeginFrame(*this, m_FrameSpeed, m_Steps.IsCounting());
		StartNewSounds();
		ShowAnimatedSprites();

		MatchWindowSize();
		UpdateCameras(0.0f);
	}

	// Only what the scene itself has silenced plays again. A radio that a script has paused stays silent
	void Scene::SetPaused(bool isPaused)
	{
		if (m_IsPaused == isPaused)
			return;

		m_IsPaused = isPaused;
		for (const std::weak_ptr<SoundPlayer>& paused : std::exchange(m_PausedSounds, {}))
		{
			if (Ref<SoundPlayer> player = paused.lock())
				player->Resume();
		}

		if (!isPaused)
			return;

		m_Registry.view<SoundPlayerComponent>().each([this](auto entity, auto& sound)
		{
			if (sound.PlaysWhilePaused || !sound.Player->IsPlaying())
				return;

			sound.Player->Pause();
			m_PausedSounds.push_back(sound.Player);
		});
	}

	void Scene::OnStop()
	{
		m_Screens.CancelPresses();
		m_Stage = Stage::Stopping;

		auto scripted = m_Registry.view<NativeScriptComponent>();
		for (entt::entity entity : std::vector<entt::entity>(scripted.begin(), scripted.end()))
		{
			if (m_Registry.valid(entity) && m_Registry.has<NativeScriptComponent>(entity))
				DestroyScripts(entity);
		}

		m_Registry.view<SoundPlayerComponent>().each([](auto entity, auto& sound)
		{
			sound.Player->Stop();
			sound.Player->SetSpeed(1.0f);
			sound.HasStarted = false;
		});

		m_Speeds.StopAll();
		m_FrameSpeed = 1.0f;
		m_EntitySpeeds = {};
		m_TimedCalls.StopAll();
		m_EntityMoves->StopAll();

		m_Screens.Clear();

		EndTalks();
		m_Stage = Stage::Stopped;
	}

	// Those of a state or the app go on, but without the entities of this scene
	void Scene::EndTalks()
	{
		Dialogues::NoteOwnerGone(this);
		Dialogues::ForgetEntitiesOf(*this);
	}

	// Gives back those that came along
	std::vector<Entity> Scene::RememberEntities(const std::string& name)
	{
		m_Remembered = CreateScope<RememberedEntities>(*this, name);
		return m_Remembered->RestoreEntities();
	}

	void Scene::StoreEntities()
	{
		if (m_Remembered)
			m_Remembered->Store();
	}

	// One that stops was stored already, and what OnDestroy does comes too late
	void Scene::StoreKnownEntities()
	{
		if (m_Remembered && (m_Stage == Stage::Built || m_Stage == Stage::Playing))
			m_Remembered->StoreKnown();
	}

	std::vector<NativeScript*> Scene::GetRunningScripts(Entity entity)
	{
		std::vector<NativeScript*> running;
		if (!entity.HasComponent<NativeScriptComponent>())
			return running;

		for (NativeScriptComponent::Slot& slot : entity.GetComponent<NativeScriptComponent>().Scripts)
		{
			if (slot.Instance)
				running.push_back(slot.Instance);
		}

		return running;
	}

	// Bind only notes which script an entity gets. This makes the ones that don't exist yet and calls their OnCreate.
	void Scene::StartNewScripts()
	{
		if (!IsPlaying())
			return;

		if (m_Remembered)
			m_Remembered->GiveBackToNew();

		if (!m_HasNewScripts)
			return;

		m_HasNewScripts = false;

		std::vector<NativeScript*> created;
		m_Registry.view<NativeScriptComponent>().each([&](auto entity, auto& nsc)
		{
			for (NativeScriptComponent::Slot& slot : nsc.Scripts)
			{
				if (slot.Instance || !slot.InstantiateScript)
					continue;

				slot.Instance = slot.InstantiateScript();
				slot.Instance->AttachedEntity = Entity{ entity, this };
				if (auto* listener = dynamic_cast<LifelongListener*>(slot.Instance))
					listener->m_Script = slot.Instance;

				slot.Instance->m_StartOrder = ++m_LastStartOrder;
				ListUpdates(*slot.Instance);

				created.push_back(slot.Instance);
			}
		});

		// Every script exists before any OnCreate, so they can find each other there
		RunScripts(created, [](NativeScript& script)
		{
			script.m_Start = ScriptStart::Running;
			script.OnCreate();
			script.m_Start = ScriptStart::Done;
		});
	}

	void Scene::RunScripts(const std::vector<NativeScript*>& scripts, const std::function<void(NativeScript&)>& run)
	{
		m_ScriptDepth++;
		for (NativeScript* script : scripts)
		{
			if (script->m_IsRemoved)
				continue;

			RunningScript running(script);
			run(*script);
		}
		EndScripts();
	}

	void Scene::UpdateScripts(const ScriptsByStart& scripts, const std::function<void(NativeScript&)>& update)
	{
		m_ScriptDepth++;

		auto next = scripts.begin();
		while (next != scripts.end())
		{
			uint64_t order = next->first;
			uint32_t changes = m_UpdateChanges;
			{
				RunningScript running(next->second);
				update(*next->second);
			}

			// Looking it up is slow, and only needed when this one or the next may be gone
			next = m_UpdateChanges == changes ? std::next(next) : scripts.upper_bound(order);
		}
		EndScripts();
	}

	// What stands still while others move keeps what was pressed, and hears it in its next step. A freeze of the whole scene does the same
	void Scene::RunFixedUpdate(NativeScript& script, float dt)
	{
		const HeardMoments& moments = Actions::GetMoments();
		const float speed = m_EntitySpeeds.GetInStep(script.GetEntity());
		if (speed == 0.0f)
		{
			script.m_KeptMoments.insert(moments.begin(), moments.end());
			return;
		}

		if (script.m_KeptMoments.empty())
		{
			script.OnFixedUpdate(dt * speed);
			return;
		}

		HeardMoments heard = std::exchange(script.m_KeptMoments, {});
		heard.insert(moments.begin(), moments.end());
		Actions::BeginStep(heard);
		script.OnFixedUpdate(dt * speed);
		Actions::EndStep();
	}

	void Scene::RunUpdate(NativeScript& script, float appSeconds)
	{
		if (!m_EntitySpeeds.StandsStill(script.GetEntity()))
			script.OnUpdate(appSeconds * m_EntitySpeeds.Get(script.GetEntity()));
	}

	void Scene::ListUpdates(NativeScript& script)
	{
		bool updates = script.m_IsUpdating && !script.m_IsRemoved;

		if (updates && script.m_HasUpdate)
			m_ScriptsWithUpdate[script.m_StartOrder] = &script;
		else
			m_ScriptsWithUpdate.erase(script.m_StartOrder);

		if (updates && script.m_HasFixedUpdate)
			m_ScriptsWithFixedUpdate[script.m_StartOrder] = &script;
		else
			m_ScriptsWithFixedUpdate.erase(script.m_StartOrder);

		m_UpdateChanges++;
	}

	// Out of the list first, because a destructor can remove more
	void Scene::EndScripts()
	{
		m_ScriptDepth--;
		if (m_ScriptDepth > 0)
			return;

		for (Scope<NativeScript>& script : std::exchange(m_DestroyedScripts, {}))
		{
			const RunningScript blocked = RunningScript::BlockFunctions(script->m_TypeName);
			script.reset();
		}
	}

	void Scene::DestroyScripts(entt::entity entity)
	{
		const std::vector<NativeScript*> scripts = GetRunningScripts({ entity, this });
		m_ScriptDepth++;
		for (const NativeScript* script : scripts)
			m_Screens.CancelPressesOf(*script);

		// The slots stay filled until the end, so scripts can still find each other in OnDestroy. One that was removed before its OnCreate hears nothing, but one that ends itself in OnCreate does
		RunScripts(scripts, [this](NativeScript& script)
		{
			m_DestroyedScripts.emplace_back(&script);
			script.m_IsRemoved = true;
			script.m_Listeners.clear();
			if (script.m_AsOwner)
				script.m_AsOwner->NameWhenGone = script.GetFullName();

			ListUpdates(script);

			if (script.m_Start != ScriptStart::Waiting)
				script.OnDestroy();
		});

		for (NativeScript* script : scripts)
		{
			if (script->m_AsOwner)
				script->m_AsOwner->Script = nullptr;

			m_Screens.CloseThoseOf(*script);
		}

		if (m_Registry.valid(entity) && m_Registry.has<NativeScriptComponent>(entity))
		{
			for (NativeScriptComponent::Slot& slot : m_Registry.get<NativeScriptComponent>(entity).Scripts)
				slot.Instance = nullptr;
		}

		EndScripts();
	}

	void Scene::OnScriptsAdded(entt::registry& registry, entt::entity entity)
	{
		registry.get<NativeScriptComponent>(entity).m_Scene = this;
		m_HasNewScripts = true;
	}

	void Scene::OnScriptsRemoved(entt::registry& registry, entt::entity entity)
	{
		DestroyScripts(entity);
	}

	void Scene::StartNewSounds()
	{
		if (!IsPlaying())
			return;

		m_Registry.view<SoundPlayerComponent>().each([this](auto entity, auto& sound)
		{
			if (sound.HasStarted || (m_IsPaused && !sound.PlaysWhilePaused))
				return;

			sound.HasStarted = true;
			GiveSpeedToSound(entity, sound);
			if (sound.PlayOnStart)
				sound.Player->Play();
		});
	}

	void Scene::GiveSpeedToSound(entt::entity entity, SoundPlayerComponent& sound)
	{
		sound.Player->SetSpeed(sound.FollowsSpeed ? m_EntitySpeeds.Get({ entity, this }) : 1.0f);
	}

	// A game can keep the player, and then it is on its own
	void Scene::OnSoundRemoved(entt::registry& registry, entt::entity entity)
	{
		if (Ref<SoundPlayer> player = registry.get<SoundPlayerComponent>(entity).Player)
			player->SetSpeed(1.0f);
	}

	void Scene::RemoveEntity(Entity entity)
	{
		if (!entity.IsValid())
			return;

		DestroyEntityTree(entity);
	}

	void Scene::DestroyEntityTree(Entity entity)
	{
		DestroyChildren(entity);

		// First, so OnDestroy can still use the entity's other components
		if (entity.HasComponent<NativeScriptComponent>())
			DestroyScripts(entity);

		DestroyChildren(entity);

		if (!entity.IsValid())
			return;

		entity.LeaveSiblings();
		m_Registry.destroy(entity);
	}

	// Each one leaves the list when it is destroyed. A script can add more in OnDestroy
	void Scene::DestroyChildren(Entity parent)
	{
		while (parent.HasComponent<ChildrenComponent>() && !parent.GetComponent<ChildrenComponent>().Children.empty())
			DestroyEntityTree(parent.GetComponent<ChildrenComponent>().Children.front());
	}

	void Scene::BeginScene(const Ref<RenderPass>& target, entt::entity mainCamera)
	{
		Entity camToUse;
		Mat4f transform;

		if (mainCamera == entt::null)
		{

			camToUse = { m_MainCamera, this };
			transform = m_MainCameraTransform;

			if (!camToUse.IsValid())
			{
				BeginScene(target, Mat4f(1.0f));
				return;
			}

			auto& camComp = m_Registry.get<CameraComponent>(camToUse);
			camComp.Camera.RecalculateProjection();
		}
		else
		{
			camToUse = { mainCamera, this };

			auto transfComp = m_Registry.get<TransformComponent>(camToUse);
			transform = transfComp.GetTransformation();
		}
		
		// Render 2D
		if (m_Registry.valid(camToUse))
		{
			auto& cam = m_Registry.get<CameraComponent>(camToUse);
			BeginScene(target, cam.Camera, transform);
		}
	}

	void Scene::BeginScene(const Ref<RenderPass>& target, Camera& camera, Mat4f transform)
	{
		BeginScene(target, camera.GetProjection() * transform.invertMatrix());
	}

	void Scene::BeginScene(const Ref<RenderPass>& target, Mat4f viewProj)
	{
		Renderer::BeginRenderPass(target, true);
		Renderer2D::BeginScene(viewProj, true);
	}
	
	void Scene::Render(bool screenOverlay) {
		auto view = m_Registry.view<RootEntityComponent>();
		if (!view.empty())
		{
			// The view lists newest first; draw in creation order
			for (auto it = view.rbegin(); it != view.rend(); ++it)
			{
				if (m_Registry.has<ScreenOverlayComponent>(*it) != screenOverlay)
					continue;

				Entity toSubmit { *it, this };
				SubmitEntity(toSubmit);
			}
		}

		FlushDrawQueue();

		if (ShapeOutlines::IsEnabled() && !screenOverlay)
			DrawColliderOutlines();
		if (PathOutlines::IsEnabled() && !screenOverlay)
		{
			for (const Path& path : PathOutlines::GetPaths(*this))
				PathOutlines::Draw(path);
		}
	}

	void Scene::DrawColliderOutlines()
	{
		auto colliders = m_Registry.view<ColliderComponent2D>();
		for (auto entity : colliders)
			ShapeOutlines::DrawCollider(colliders.get<ColliderComponent2D>(entity), Entity{ entity, this }.GetDrawnTransform());

		auto maps = m_Registry.view<TileMapColliderComponent, TileMapComponent>();
		for (auto entity : maps)
		{
			if (const Ref<TileMap>& map = maps.get<TileMapComponent>(entity).Map.Get())
				ShapeOutlines::DrawMapEdge(*map, maps.get<TileMapColliderComponent>(entity), Entity{ entity, this }.GetDrawnTransform());
		}
	}

	void Scene::EndScene() {
		Renderer2D::EndScene();
		Renderer::EndRenderPass();
	}

	static bool IsSeen(const Vec3f& center, const Vec2f& size, const Vec3f& rotation)
	{
		Quat turn(rotation);

		return Renderer2D::GetSeenArea().CanSee(center, turn.Rotate({ size.X * 0.5f, 0.0f, 0.0f }), turn.Rotate({ 0.0f, size.Y * 0.5f, 0.0f }));
	}

	static void DrawLineIfSeen(const Vec3f& start, const Vec3f& end, const Vec4f& color)
	{
		if (Renderer2D::GetSeenArea().CanSee((start + end) * 0.5f, (end - start) * 0.5f, Vec3f(0.0f)))
			Renderer2D::DrawLine(start, end, color);
	}

	// A child can be seen when its parent can't, so each is judged by itself
	void Scene::SubmitEntity(Entity entity, const Mat4f& modelMat)
	{
		THN_PROFILE_FUNCTION();
		TransformComponent transform = m_Physics->GetDrawnLocal(entity);

		const SpriteRendererComponent* sprite = entity.HasComponent<SpriteRendererComponent>() ? &entity.GetComponent<SpriteRendererComponent>() : nullptr;
		const bool isHidden = sprite && sprite->Hidden;
		if (sprite && !isHidden)
		{
			if (sprite->Type == SpriteRendererComponent::RenderType::QUAD)
				QueueSprite(entity, WorldTransform(entity, modelMat));
			else if (sprite->Type == SpriteRendererComponent::RenderType::LINE)
				DrawLineIfSeen(transform.LineCoords[0], transform.LineCoords[1], sprite->Color);
		}

		if (entity.HasComponent<TileMapComponent>() && entity.GetComponent<TileMapComponent>().Map.Get())
			QueueTileMap(entity, WorldTransform(entity, modelMat));

		if (entity.HasComponent<TextComponent>())
		{
			const auto& text = entity.GetComponent<TextComponent>();
			if (!text.Hidden)
			{
				const TransformComponent world = WorldTransform(entity, modelMat);
				m_DrawQueue.push_back({ text.SortLayer, world.Translation.Y, entity, world, QueuedKind::Text, -1 });
			}
		}

		if(entity.HasComponent<MeshComponent>()) {
			Ref<Mesh> mesh = entity.GetComponent<MeshComponent>().Mesh.Get();
			if (mesh) {
				Renderer::SubmitMesh(mesh, modelMat * transform.GetTransformation(), nullptr, (int)entity.GetID());
			}
		}

		if (entity.HasComponent<ChildrenComponent>() && !isHidden)
		{
			auto& children = entity.GetComponent<ChildrenComponent>().Children;
			for (auto child : children)
			{
				Entity toSubmit{ child, this };
				SubmitEntity(toSubmit, transform.GetChildSpace(modelMat, toSubmit.GetComponent<TransformComponent>()));
			}
		}
	}

	static SpriteBox GetSpriteBox(const SpriteRendererComponent& sprite, const TransformComponent& world)
	{
		const Ref<Sprite>& asset = sprite.Sprite.Get();
		if (!asset)
			return { world.Translation, world.Scale };

		const Vec2f size = asset->GetWorldSize();
		const Vec2f center = asset->GetCenterFromPivot(sprite.FlipX, sprite.FlipY);

		return {
			world.Translation + Quat(world.Rotation).Rotate({ center.X * world.Scale.X, center.Y * world.Scale.Y, 0.0f }),
			{ size.X * world.Scale.X, size.Y * world.Scale.Y, world.Scale.Z }
		};
	}

	static float GetSortY(const SpriteRendererComponent& sprite, const TransformComponent& world)
	{
		if (!sprite.YSort)
			return std::numeric_limits<float>::max();

		const float foot = sprite.Sprite.Get() ? world.Translation.Y : world.Translation.Y - world.Scale.Y * 0.5f;

		return foot + sprite.SortOffset;
	}

	// The shapes of a picture can be much larger than itself, so with their outlines on every sprite is drawn
	void Scene::QueueSprite(Entity entity, const TransformComponent& world)
	{
		const auto& sprite = entity.GetComponent<SpriteRendererComponent>();
		const SpriteBox box = GetSpriteBox(sprite, world);
		if (ShapeOutlines::IsEnabled() || IsSeen(box.Center, { box.Size.X, box.Size.Y }, world.Rotation))
			m_DrawQueue.push_back({ sprite.SortLayer, GetSortY(sprite, world), entity, world, QueuedKind::Sprite, -1 });
	}

	void Scene::QueueTileMap(Entity entity, const TransformComponent& world)
	{
		const TileMap& map = *entity.GetComponent<TileMapComponent>().Map.Get();
		ReportWrongTiles(map);

		const auto& layers = map.GetLayers();
		for (size_t i = 0; i < layers.size(); i++)
		{
			if (layers[i].Visible)
				m_DrawQueue.push_back({ layers[i].SortLayer, std::numeric_limits<float>::max(), entity, world, QueuedKind::TileLayer, (int)i });
		}
	}

	void Scene::FlushDrawQueue()
	{
		THN_PROFILE_FUNCTION();
		std::stable_sort(m_DrawQueue.begin(), m_DrawQueue.end(), [](const QueuedDraw& a, const QueuedDraw& b) {
			if (a.Layer != b.Layer)
				return a.Layer < b.Layer;

			return a.SortY > b.SortY;
		});

		for (const QueuedDraw& queued : m_DrawQueue)
		{
			Entity entity { queued.Source, this };
			switch (queued.Kind)
			{
				case QueuedKind::Sprite:    DrawSprite(entity, queued.World); break;
				case QueuedKind::TileLayer: DrawTileMapLayer(entity, queued.World, (size_t)queued.TileLayer); break;
				case QueuedKind::Text:      DrawText(entity, queued.World); break;
			}
		}

		m_DrawQueue.clear();
	}

	void Scene::DrawSprite(Entity entity, const TransformComponent& world)
	{
		auto& sprite = entity.GetComponent<SpriteRendererComponent>();
		const SpriteBox box = GetSpriteBox(sprite, world);

		Renderer2D::SetMaterial(sprite.Material.Get());
		if (const Ref<Sprite>& asset = sprite.Sprite.Get())
		{
			Renderer2D::DrawQuad(box.Center, box.Size, world.Rotation, asset->GetTexture(), sprite.TilingFactor, sprite.Color, sprite.FlipX, sprite.FlipY, (int)entity.GetID());

			if (ShapeOutlines::IsEnabled())
				ShapeOutlines::DrawSprite(entity, *asset, world, sprite.FlipX, sprite.FlipY);
		}
		else if (sprite.Texture)
			Renderer2D::DrawQuad(box.Center, box.Size, world.Rotation, sprite.Texture, sprite.TilingFactor, sprite.Color, sprite.FlipX, sprite.FlipY, (int)entity.GetID());
		else
			Renderer2D::DrawQuad(box.Center, box.Size, world.Rotation, sprite.Color, (int)entity.GetID());
	}

	// Its size is only known once its letters are placed, which has to be done anyway
	void Scene::DrawText(Entity entity, const TransformComponent& world)
	{
		const auto& text = entity.GetComponent<TextComponent>();

		TextParams params;
		params.Size = text.Size * world.Scale.Y;
		params.Color = text.Color;
		params.MaxWidth = text.MaxWidth * world.Scale.Y;
		params.Align = text.Align;
		params.RichText = text.RichText;
		params.PromptSize = text.PromptSize;

		Ref<Font> font = text.Font.Get() ? text.Font.Get()->GetFont() : Font::GetDefault();
		if (!font)
			return;

		const TextLayout layout = LayoutText(text.GetWords(), *font, params);
		const Vec2f center = (layout.Bounds.Min + layout.Bounds.Max) * 0.5f;
		if (IsSeen(world.Translation + Quat(world.Rotation).Rotate({ center.X, center.Y, 0.0f }), layout.Bounds.GetSize(), world.Rotation))
			Renderer2D::DrawString(layout, world.Translation, (int)entity.GetID(), world.Rotation);
	}

	void Scene::RenderScreenOverlay()
	{
		Mat4f windowPointsProj = Mat4f::orthographic(0.0f, (float)m_ViewportWidth, (float)m_ViewportHeight, 0.0f, -1.0f, 1.0f);

		Renderer2D::EndScene();
		Renderer2D::BeginScene(windowPointsProj, false);
		Render(true);
	}

	static std::optional<uint32_t> FindWrongTile(const TileMapLayer& layer, uint32_t tileCount)
	{
		const int32_t* tiles = layer.Tiles.data();
		for (size_t i = 0; i < layer.Tiles.size(); i++)
		{
			if (tiles[i] >= (int32_t)tileCount)
				return (uint32_t)i;
		}

		return std::nullopt;
	}

	// The whole map is looked at when it is shown first and after each change, wherever the camera is.
	// One error for each map, and another if its tile set gets another number of tiles. In every frame it would hide all other messages
	void Scene::ReportWrongTiles(const TileMap& map)
	{
		const uint32_t count = map.GetTileSet() ? map.GetTileSet()->GetTileCount() : 0;
		CheckedMap& checked = m_CheckedMaps[map.GetID()];
		if (count == 0 || count == checked.ReportedTileCount || (map.GetVersion() == checked.Version && count == checked.TileCount))
			return;

		checked.Version = map.GetVersion();
		checked.TileCount = count;

		for (const TileMapLayer& layer : map.GetLayers())
		{
			const std::optional<uint32_t> wrong = layer.Visible ? FindWrongTile(layer, count) : std::nullopt;
			if (!wrong)
				continue;

			checked.ReportedTileCount = count;
			LOG_ERR("[TileMap] %s has tile %d in column %u and row %u of its layer %s, but its tile set has %u tiles, counted from 0. This cell and all like it stay empty\n",
				map.GetCodeNameOrID().c_str(), layer.Tiles[*wrong], *wrong % map.GetWidth(), *wrong / map.GetWidth(), layer.Name.c_str(), count);
			return;
		}
	}

	// One tile more on each side. All of them if it can't be said which are seen
	static CellRange GetSeenCells(const TileMap& map, const TransformComponent& world)
	{
		Quat rotation(world.Rotation);
		const Vec3f toNextColumn = rotation.Rotate({ map.GetTileSize() * world.Scale.X, 0.0f, 0.0f });
		const Vec3f toNextRow = rotation.Rotate({ 0.0f, -map.GetTileSize() * world.Scale.Y, 0.0f });

		const std::optional<AABB2D> seen = Renderer2D::GetSeenArea().CountIn(world.Translation, toNextColumn, toNextRow);
		if (!seen)
			return { 0, map.GetWidth(), 0, map.GetHeight() };

		const auto getCell = [](float place, uint32_t count) { return (uint32_t)std::clamp(std::floor(place), 0.0f, (float)count); };

		return {
			getCell(seen->Min.X - 1.0f, map.GetWidth()), getCell(seen->Max.X + 2.0f, map.GetWidth()),
			getCell(seen->Min.Y - 1.0f, map.GetHeight()), getCell(seen->Max.Y + 2.0f, map.GetHeight())
		};
	}

	void Scene::DrawTileMapLayer(Entity entity, const TransformComponent& world, size_t layerIndex)
	{
		THN_PROFILE_FUNCTION();
		const TileMap& map = *entity.GetComponent<TileMapComponent>().Map.Get();
		const Ref<TileSet>& tiles = map.GetTileSet();
		const uint32_t tileCount = tiles ? tiles->GetTileCount() : 0;
		if (tileCount == 0)
			return;

		Quat rotation(world.Rotation);

		Renderer2D::SetMaterial(nullptr);

		float tileWidth = map.GetTileSize() * world.Scale.X;
		float tileHeight = map.GetTileSize() * world.Scale.Y;
		Vec3f tileScale = { tileWidth, tileHeight, 1.0f };

		const TileMapLayer& layer = map.GetLayers()[layerIndex];

		const CellRange seen = GetSeenCells(map, world);
		for (uint32_t y = seen.Top; y < seen.Bottom; y++)
		{
			for (uint32_t x = seen.Left; x < seen.Right; x++)
			{
				int32_t tile = layer.Tiles[y * map.GetWidth() + x];
				if (tile < 0 || (uint32_t)tile >= tileCount)
					continue;

				const Ref<Texture2D>& texture = tiles->GetTile((uint32_t)tile);
				if (!texture)
					continue;

				Vec3f position = world.Translation + rotation.Rotate({ (x + 0.5f) * tileWidth, (y + 0.5f) * -tileHeight, 0.0f });
				Renderer2D::DrawQuad(position, tileScale, world.Rotation, texture, 1.0f, layer.Tint, false, false, (int)entity.GetID());
			}
		}

		if (ShapeOutlines::IsEnabled())
			ShapeOutlines::DrawTiles(map, layer, world);
	}

	void Scene::UpdateAnimators(float appSeconds)
	{
		THN_PROFILE_FUNCTION();
		std::vector<std::pair<Entity, std::vector<std::string>>> reached;

		auto view = m_Registry.view<SpriteAnimatorComponent, SpriteRendererComponent>();
		for (auto entity : view)
		{
			const Ref<AnimInstance>& animator = view.get<SpriteAnimatorComponent>(entity).Animator;
			if (!animator)
				continue;

			animator->Update(appSeconds * m_EntitySpeeds.Get({ entity, this }));

			std::vector<std::string> names = animator->TakeReachedNotifies();
			if (!names.empty())
				reached.push_back({ Entity{ entity, this }, std::move(names) });
		}

		for (const auto& [entity, names] : reached)
		{
			for (const std::string& name : names)
				RunScripts(GetRunningScripts(entity), [&name](NativeScript& script) { script.OnNotify(name); });
		}
	}

	void Scene::ShowAnimatedSprites()
	{
		auto view = m_Registry.view<SpriteAnimatorComponent, SpriteRendererComponent>();
		for (auto entity : view)
		{
			auto [animator, sprite] = view.get<SpriteAnimatorComponent, SpriteRendererComponent>(entity);
			if (!animator.Animator)
				continue;

			if (Ref<Texture2D> texture = animator.Animator->GetTexture())
			{
				sprite.Texture = texture;
				sprite.Sprite = animator.Animator->GetSprite();
			}
			sprite.FlipX = animator.Animator->IsFlippedX();
			animator.Animator->CollectShownPicture();
		}
	}

	TimeHandle Scene::ChangeSpeed(float speed, const SpeedOptions& options)
	{
		return m_Speeds.Add(speed, options);
	}

	// Ends with the scene, and also with the script that gives a function. While the scene is left it would end at once. That is an error, but not for a script that goes with it
	void Scene::RunAsOwner(TaskKind kind, const char* call, const std::function<void(TimedCalls& calls, const SequenceOwner& owner)>& start)
	{
		if (m_Stage != Stage::Stopping)
			start(m_TimedCalls, SequenceOwner { .SceneSpeeds = &m_Speeds, .OfTalks = GetTalkOwner() });
		else if (RunningScript::GetOwners().AreAllThere())
			LOG_ERR("[Scene] %s is called while the scene %s is left. It would end with the scene at once, so nothing happens\n", call, m_Name.c_str());
	}

	TalkOwner Scene::GetTalkOwner() const
	{
		return { .Object = this, .SceneName = m_Name, .SecondsPlayed = &m_SecondsPlayed };
	}

	void Scene::BeginSpeeds(bool countsSteps)
	{
		m_FrameSpeed = m_Speeds.BeginFrame();
		m_EntitySpeeds.BeginFrame(*this, m_FrameSpeed, countsSteps);
	}

	// Slower means fewer steps of the same length. In a pause they wait, so it goes on at the same time between two of them, or everything would jump
	void Scene::AddFrame(float ts, float step, uint32 maxSteps)
	{
		m_TimedCalls.StartFrame();
		BeginSpeeds(true);
		if (m_IsPaused)
		{
			m_Steps.AddPausedFrame();
			return;
		}

		const float mostTime = step * maxSteps, stepTime = ts * m_EntitySpeeds.GetOfSteps();
		m_Steps.AddFrame(stepTime, step, maxSteps);
		WarnTooFastForPhysics(ts <= mostTime && stepTime > mostTime, maxSteps);
	}

	// Only when it goes on. A single frame that took long is no reason to raise a number
	void Scene::WarnTooFastForPhysics(bool isTooFast, uint32 maxSteps)
	{
		constexpr uint32 framesUntilWarning = 10;
		m_FramesTooFast = isTooFast ? m_FramesTooFast + 1 : 0;
		if (m_FramesTooFast < framesUntilWarning || std::exchange(m_HasWarnedAboutSpeed, true))
			return;

		LOG_WRN("[Scene] At speed %.2f, %s needs more than %u steps in a frame, so its physics falls behind its scripts. Raise MaxFixedSteps in the ApplicationSpecification\n", m_FrameSpeed, m_Name.c_str(), maxSteps);
	}

	// Only a scene that counts its own steps can take fewer of them. One that a layer runs itself can't
	void Scene::WarnThatStepsIgnoreSpeed()
	{
		if (m_Steps.IsCounting() || GetSpeed() == 1.0f || std::exchange(m_HasWarnedAboutLayerSteps, true))
			return;

		LOG_WRN("[Scene] %s has the speed %.2f, but a layer calls its OnFixedUpdateRuntime, so its physics doesn't follow. A scene that Scenes runs does\n", m_Name.c_str(), GetSpeed());
	}

	void Scene::UpdateScreens(float appSeconds)
	{
		m_Screens.Update(appSeconds * m_FrameSpeed, appSeconds, m_IsPaused);
	}

	// A layer can run a scene in a part of the window or in none, so nobody knows how large its screens are
	void Scene::WarnThatScreensAreNotShown()
	{
		if (m_HasWarnedAboutScreens || m_Screens.GetFromBack().empty())
			return;

		m_HasWarnedAboutScreens = true;
		LOG_WRN("[Scene] A layer runs %s, so its screens aren't shown. Those of a scene that Scenes runs are, and those of a state\n", m_Name.c_str());
	}

	// A scene that a layer runs itself gets its steps together with the layer
	float Scene::GetFixedAlpha() const
	{
		return m_Steps.IsCounting() ? m_Steps.GetAlpha() : AppSteps::GetAlpha();
	}

	bool Scene::RunNextStep()
	{
		return !m_IsPaused && m_Steps.RunNext([this](float dt) { OnFixedUpdateRuntime(dt); });
	}

	void Scene::OnFixedUpdateRuntime(float dt)
	{
		THN_PROFILE_FUNCTION();
		if (m_IsPaused)
			return;

		WarnThatStepsIgnoreSpeed();

		StartNewScripts();
		UpdateScripts(m_ScriptsWithFixedUpdate, [this, dt](NativeScript& script) { RunFixedUpdate(script, dt); });

		// Entities made in this step hear their first events
		StartNewScripts();
		if (!IsPlaying())
			return;

		m_EntityMoves->BeginStep(dt);
		m_Physics->Step(dt);
		m_EntityMoves->EndStep(dt);
	}

	// Scripts can add entities at any point here, so new scripts are started before each part that needs them
	void Scene::UpdateScriptsAndAnimators(float appSeconds)
	{
		{
			THN_PROFILE_SCOPE("Update scripts");

			// Added since the last frame, such as in a physics step: they get this OnUpdate
			StartNewScripts();
			UpdateScripts(m_ScriptsWithUpdate, [this, appSeconds](NativeScript& script) { RunUpdate(script, appSeconds); });

			// Added in OnUpdate: they hear the notifies of their first animation frame
			StartNewScripts();
		}

		UpdateAnimators(appSeconds);

		// Added in OnNotify: their OnCreate runs before they are first drawn
		StartNewScripts();
		StartNewSounds();
		ShowAnimatedSprites();
	}

	// The app's time comes in. All in the scene gets its own, but how long a speed lasts is the app's, or a freeze would never end
	void Scene::OnUpdateRuntime(float appSeconds)
    {
		THN_PROFILE_FUNCTION();
		if (m_IsPaused)
		{
			m_TimedCalls.UpdateInPause(appSeconds);
			StartNewSounds();
			WarnWithoutCamera();
			return;
		}

		if (!m_Steps.IsCounting())
			BeginSpeeds(false);

		const float ts = appSeconds * m_FrameSpeed;
		m_SecondsPlayed += ts;
		m_AppSecondsPlayed += appSeconds;
		MatchWindowSize();

		m_Physics->BeginFrame(appSeconds * m_EntitySpeeds.GetOfSteps(), GetFixedAlpha());

		m_TimedCalls.Update(ts, appSeconds);
		UpdateScriptsAndAnimators(appSeconds);

		UpdateCameras(appSeconds);

		// Update audio
		{
			THN_PROFILE_SCOPE("Update audio");
			auto listeners = m_Registry.view<AudioListenerComponent>();
			for (auto entity : listeners)
			{
				if (!listeners.get<AudioListenerComponent>(entity).IsActiveListener)
					continue;

				TransformComponent transform = Entity{ entity, this }.GetWorldTransform();
				Quat rotation = Quat(transform.Rotation);
				Audio::SetListener(transform.Translation, rotation.GetForwardVec(), rotation.GetUpVec());
				break;
			}

			auto sounds = m_Registry.view<SoundPlayerComponent>();
			for (auto entity : sounds)
			{
				auto& sound = sounds.get<SoundPlayerComponent>(entity);
				sound.Player->SetPosition(Entity{ entity, this }.GetWorldTransform().Translation);
				GiveSpeedToSound(entity, sound);
			}
		}

		PlaceMainCamera();
		WarnWithoutCamera();

		if (!m_Steps.IsCounting())
		{
			WarnThatScreensAreNotShown();
			m_Screens.DeleteClosed();
		}

		m_Speeds.EndFrame(appSeconds);
	}

	// The window and cameras can change while no update runs, such as in a pause
	void Scene::OnDrawRuntime()
	{
		THN_PROFILE_FUNCTION();

		MatchWindowSize();
		m_Registry.view<CameraComponent>().each([this](auto entity, auto& camera) { FitToViewport(camera); });
		PlaceMainCamera();

		Renderer::SetSceneTime(m_SecondsPlayed);

		PreparePostPasses();
		bool drawsPostEffects = !m_PostEffects.empty() && m_PostPasses[0];
		const Ref<RenderPass>& target = drawsPostEffects ? m_PostPasses[0] : m_RenderPass;

		BeginScene(target);
		if (m_MainCamera != entt::null)
			Render();

		if (!drawsPostEffects)
			RenderScreenOverlay();
		EndScene();

		RenderPostEffects();
    }

	void Scene::FitToViewport(CameraComponent& camera)
	{
		if (!camera.FixedAspectRatio)
			camera.Camera.SetViewportSize(m_ViewportWidth, m_ViewportHeight);
	}

	// After the scripts, or a camera would show where its target was in the last frame
	void Scene::UpdateCameras(float appSeconds)
	{
		auto cameras = m_Registry.view<CameraComponent>();
		for (auto entity : cameras)
		{
			CameraComponent& camera = cameras.get<CameraComponent>(entity);
			FitToViewport(camera);

			const float ts = appSeconds * m_EntitySpeeds.Get({ entity, this });
			auto* follow = m_Registry.try_get<CameraFollowComponent2D>(entity);
			const bool isMovedByEngine = m_EntityMoves->IsMoving({ entity, this }) || m_FieldAnimations->IsTranslating({ entity, this });
			if (follow && isMovedByEngine)
				follow->Wait();
			else if (follow)
				follow->MoveCamera({ entity, this }, camera.Camera.GetViewSize(), ts);

			camera.Shake.Update(ts);
		}
	}

	void Scene::PlaceMainCamera()
	{
		if (m_MainCamera == entt::null)
			return;

		const CameraComponent& camera = m_Registry.get<CameraComponent>(m_MainCamera);
		TransformComponent drawn = Entity{ m_MainCamera, this }.GetDrawnTransform();

		Vec2f shake = camera.Shake.GetOffset();
		drawn.Translation += Quat(drawn.Rotation).Rotate({ shake.X, shake.Y, 0.0f });

		if (camera.RoundsToPixels && drawn.Rotation == Vec3f())
		{
			const Vec2u size = GetSizeInRealPixels();
			Vec2f rounded = camera.Camera.RoundToPixels({ drawn.Translation.X, drawn.Translation.Y }, Vec2f((float)size.X, (float)size.Y));
			drawn.Translation = { rounded.X, rounded.Y, drawn.Translation.Z };
		}

		m_MainCameraTransform = drawn.GetTransformation();
	}

	template <typename T>
	static bool IsAnyInWorld(Scene& scene)
	{
		auto view = scene.GetView<T>();
		return std::any_of(view.begin(), view.end(), [&scene](entt::entity handle)
		{
			return !Entity(handle, &scene).GetRoot().HasComponent<ScreenOverlayComponent>();
		});
	}

	// A menu can do without one. Anything in the world would be missing without a word
	void Scene::WarnWithoutCamera()
	{
		if (m_MainCamera != entt::null || m_HasWarnedAboutCamera)
			return;

		bool isWorldEmpty = !IsAnyInWorld<SpriteRendererComponent>(*this) && !IsAnyInWorld<TileMapComponent>(*this)
			&& !IsAnyInWorld<TextComponent>(*this) && !IsAnyInWorld<MeshComponent>(*this);
		if (isWorldEmpty)
			return;

		m_HasWarnedAboutCamera = true;
		LOG_WRN("[Scene] %s has no camera, so only its screen overlay is drawn. Add one with CreateEntity(\"Camera\").AddComponent<CameraComponent>()\n", m_Name.c_str());
	}

	// A framebuffer keeps the color it was made with, so the post passes are made again
	void Scene::SetClearColor(const Vec4f& color)
	{
		if (m_RenderPass->GetSpecification().ClearColor == color)
			return;

		m_RenderPass->GetSpecification().ClearColor = color;

		m_PostPasses[0] = nullptr;
		m_PostPasses[1] = nullptr;
	}

	void Scene::AddPostEffect(const AssetRef<Material>& effect)
	{
		m_PostEffects.push_back(effect);
	}

	void Scene::RemovePostEffect(const Ref<Material>& effect)
	{
		m_PostEffects.erase(std::remove_if(m_PostEffects.begin(), m_PostEffects.end(), [&](const AssetRef<Material>& added) { return added.Get() == effect; }), m_PostEffects.end());
	}

	// The viewport of a scene in the window is in points
	Vec2u Scene::GetSizeInRealPixels() const
	{
		const bool isInWindow = Application::Get() && !m_RenderPass->GetSpecification().TargetFramebuffer;
		return isInWindow ? Application::Get()->GetWindow()->GetSizeInRealPixels() : Vec2u(m_ViewportWidth, m_ViewportHeight);
	}

	void Scene::PreparePostPasses()
	{
		const Vec2u size = GetSizeInRealPixels();
		if (m_PostEffects.empty() || size.X == 0 || size.Y == 0)
			return;

		uint32_t needed = m_PostEffects.size() > 1 ? 2 : 1;
		for (uint32_t i = 0; i < needed; i++)
		{
			if (!m_PostPasses[i])
			{
				FramebufferSpecification fbSpec;
				fbSpec.Width = size.X;
				fbSpec.Height = size.Y;
				fbSpec.Attachments = { FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::Depth };
				fbSpec.ClearColor = m_RenderPass->GetSpecification().ClearColor;

				RenderPassSpecification passSpec;
				passSpec.TargetFramebuffer = Framebuffer::Create(fbSpec);
				m_PostPasses[i] = RenderPass::Create(passSpec);
				continue;
			}

			Ref<Framebuffer> fb = m_PostPasses[i]->GetSpecification().TargetFramebuffer;
			if (fb->GetSpecification().Width != size.X || fb->GetSpecification().Height != size.Y)
				fb->Resize(size.X, size.Y);
		}
	}

	void Scene::RenderPostEffects()
	{
		if (m_PostEffects.empty() || !m_PostPasses[0])
			return;

		Vec3f position = { 0.0f, 0.0f, 0.0f };
		Vec3f fullScreen = { 2.0f, 2.0f, 1.0f };
		Vec3f rotation = { 0.0f, 0.0f, 0.0f };

		for (size_t i = 0; i < m_PostEffects.size(); i++)
		{
			bool last = i + 1 == m_PostEffects.size();
			Ref<Texture2D> source = m_PostPasses[i % 2]->GetSpecification().TargetFramebuffer->GetColorTexture();

			Renderer::BeginRenderPass(last ? m_RenderPass : m_PostPasses[(i + 1) % 2], true);
			Renderer2D::BeginScene(Mat4f(1.0f), false);
			Renderer2D::SetMaterial(m_PostEffects[i].Get());
			Renderer2D::DrawQuad(position, fullScreen, rotation, source);
			if (last)
				RenderScreenOverlay();
			Renderer2D::EndScene();
			Renderer::EndRenderPass();
		}
	}

	void Scene::OnUpdateEditor(float ts, EditorCamera& camera)
    {
		THN_PROFILE_FUNCTION();
		Mat4f vp = camera.GetViewProjection();
		Renderer2D::BeginScene(vp, true);

        
		auto view = m_Registry.view<RootEntityComponent>();
		if (!view.empty())
		{
			for (auto entity : view)
			{
				Entity toSubmit { entity, this };
				SubmitEntity(toSubmit);
			}
		}

		FlushDrawQueue();

		Renderer2D::EndScene();
    }

	void Scene::MatchWindowSize()
	{
		if (!Application::Get() || m_RenderPass->GetSpecification().TargetFramebuffer)
			return;

		Ref<Window> window = Application::Get()->GetWindow();
		uint32_t width = window->GetWidth();
		uint32_t height = window->GetHeight();
		if (width == 0 || height == 0)
			return;

		if (width != m_ViewportWidth || height != m_ViewportHeight)
			OnViewportResize(width, height);
	}

    void Scene::OnViewportResize(uint32_t width, uint32_t height)
    {
        m_ViewportWidth = width;
		m_ViewportHeight = height;

		// Resize our non-FixedAspectRatio cameras
		auto view = m_Registry.view<CameraComponent>();
		for (auto entity : view)
			FitToViewport(view.get<CameraComponent>(entity));
    }

}