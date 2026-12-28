#include "Entity.h"
#include "Scene.h"
#include "Components.h"

#include <Physics/PhysicsWorld2D.h>
#include <Utils/Logging.h>
#include <Utils/UsedNames.h>

#include <algorithm>
#include <optional>

namespace Thane{
	static constexpr char s_DefaultName[] = "Entity";
	static constexpr char s_Digits[]      = "0123456789";

	Mat4f TransformComponent::GetChildSpace(const Mat4f& space, const TransformComponent& child) const
	{
		if (child.InheritScale)
			return space * GetTransformation();

		return space * Mat4f::translation(Translation) * Quat(Rotation).AsMat4f();
	}

	AABB2D TransformComponent::GetPlacedBounds(const AABB2D& local) const
	{
		Quat rotation(Rotation);
		std::optional<AABB2D> bounds;
		for (const Vec2f& corner : { local.Min, Vec2f(local.Max.X, local.Min.Y), local.Max, Vec2f(local.Min.X, local.Max.Y) })
		{
			Vec3f placed = Translation + rotation.Rotate({ corner.X * Scale.X, corner.Y * Scale.Y, 0.0f });
			AABB2D point = { { placed.X, placed.Y }, { placed.X, placed.Y } };
			bounds = bounds ? bounds->GetUnion(point) : point;
		}

		return *bounds;
	}

	using GetLocal = TransformComponent (*)(Entity);

	static TransformComponent GetTransform(Entity entity)
	{
		return entity.GetComponent<TransformComponent>();
	}

	static TransformComponent GetDrawn(Entity entity)
	{
		return entity.GetScene()->GetPhysics().GetDrawnLocal(entity);
	}

	static Mat4f GetParentSpace(Entity entity, GetLocal getLocal)
	{
		Entity parent = entity.GetParent();
		if (!parent)
			return Mat4f(1.0f);

		return getLocal(parent).GetChildSpace(GetParentSpace(parent, getLocal), entity.GetComponent<TransformComponent>());
	}

	static TransformComponent GetInWorld(Entity entity, GetLocal getLocal)
	{
		TransformComponent world = getLocal(entity);
		if (!entity.HasComponent<RootEntityComponent>())
			world.SetTransformation(GetParentSpace(entity, getLocal) * world.GetTransformation());

		return world;
	}

	// Along an axis in which the parent has no size, it stays where it is
	Vec3f Entity::GetPlaceSeenFromParent(const Vec3f& placeInWorld) const
	{
		Entity parent = GetParent();
		if (!parent)
			return placeInWorld;

		const TransformComponent& around = parent.GetComponent<TransformComponent>();
		Vec3f place = Quat(around.Rotation).Conjugate().Rotate(parent.GetPlaceSeenFromParent(placeInWorld) - around.Translation);

		const TransformComponent& own = GetComponent<TransformComponent>();
		for (int i = 0; i < 3 && own.InheritScale; i++)
			place[i] = around.Scale[i] != 0.0f ? place[i] / around.Scale[i] : own.Translation[i];

		return place;
	}

	Vec3f Entity::GetPlaceInWorld(const Vec3f& seenFromParent) const
	{
		if (!GetParent())
			return seenFromParent;

		TransformComponent world;
		world.SetTransformation(GetParentSpace(*this, &GetTransform) * Mat4f::translation(seenFromParent));

		return world.Translation;
	}

    Entity::Entity(entt::entity handle, Thane::Scene* scene)
		: EntityHandle(handle), ParentScene(scene) {}


	bool Entity::IsValid() const
	{
		if (!ParentScene) return false;

		return ParentScene->m_Registry.valid(EntityHandle);
	}

	const std::string& Entity::GetName() const
	{
		return GetComponent<IdentityComponent>().Name;
	}

	UsedNames& Entity::GetSiblingNames() const
	{
		Entity parent = GetParent();
		return parent ? parent.GetComponent<ChildrenComponent>().Names : ParentScene->m_RootNames;
	}

	void Entity::TakeFreeName(const std::string& wanted)
	{
		UsedNames& names = GetSiblingNames();
		std::string free = names.FindFree(wanted, s_DefaultName);

		names.Add(free);
		GetComponent<IdentityComponent>().Name = free;
	}

	void Entity::SetName(const std::string& name)
	{
		GetSiblingNames().Remove(GetName());
		TakeFreeName(name);

		GetComponent<IdentityComponent>().WantedName = name.empty() ? s_DefaultName : name;
	}

	// Also with a number behind it
	bool Entity::HasDefaultName() const
	{
		const std::string& name = GetName();
		return name.substr(0, name.find_last_not_of(s_Digits) + 1) == s_DefaultName;
	}

	// In a circle none would be the root, and looking for it would never end
	void Entity::SetParent(Entity parent)
	{
		if (!parent.IsValid() || parent.ParentScene != ParentScene)
		{
			LOG_ERR("[Scene] %s stays where it is, because its new parent is empty, was removed or is in another scene\n", GetName().c_str());
			return;
		}

		if (parent.IsPartOf(*this))
		{
			LOG_ERR("[Scene] %s can't be the parent of %s, because it is a part of it\n", parent.GetName().c_str(), GetName().c_str());
			return;
		}

		LeaveSiblings();

		if (HasComponent<RootEntityComponent>())
			RemoveComponent<RootEntityComponent>();

		auto& children = ParentScene->m_Registry.get_or_emplace<ChildrenComponent>(parent).Children;
		children.push_back(*this);
		AddComponent<ParentComponent>(parent);

		TakeFreeName(GetName());
	}

	void Entity::ClearParent()
	{
		LeaveSiblings();

		if (!HasComponent<RootEntityComponent>())
			AddComponent<RootEntityComponent>();

		TakeFreeName(GetName());
	}

	void Entity::LeaveSiblings()
	{
		GetSiblingNames().Remove(GetName());

		if (Entity parent = GetParent()) {
			auto& children = parent.GetComponent<ChildrenComponent>().Children;
			auto place = std::find(children.begin(), children.end(), *this);
			if (place != children.end())
				children.erase(place);
		}

		if (HasComponent<ParentComponent>())
			RemoveComponent<ParentComponent>();
	}

	TransformComponent Entity::GetWorldTransform() const
	{
		return GetInWorld(*this, &GetTransform);
	}

	TransformComponent Entity::GetDrawnTransform() const
	{
		return GetInWorld(*this, &GetDrawn);
	}

	void Entity::SetWorldTranslation(const Vec3f& place) const
	{
		GetComponent<TransformComponent>().Translation = GetPlaceSeenFromParent(place);
	}

	void Entity::SetWorldRotation(const Vec3f& rotation) const
	{
		TransformComponent local;
		if (Entity parent = GetParent())
			local.SetTransformation(Quat(parent.GetWorldTransform().Rotation).Conjugate().AsMat4f() * Quat(rotation).AsMat4f());
		else
			local.Rotation = rotation;

		GetComponent<TransformComponent>().Rotation = local.Rotation;
	}

	Entity Entity::GetParent() const
	{
		if (!HasComponent<ParentComponent>())
			return {};

		Entity parent = GetComponent<ParentComponent>().Parent;
		return parent.IsValid() ? parent : Entity();
	}

	Entity Entity::GetRoot() const
	{
		Entity root = *this;
		while (Entity parent = root.GetParent())
			root = parent;

		return root;
	}

	// Also of itself
	bool Entity::IsPartOf(const Entity& whole) const
	{
		for (Entity entity = *this; entity; entity = entity.GetParent())
		{
			if (entity == whole)
				return true;
		}

		return false;
	}

}