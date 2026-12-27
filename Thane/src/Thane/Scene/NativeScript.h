#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <Actions/Actions.h>
#include <Dialogue/Talk.h>
#include <Events/Events.h>
#include <Motion/MotionCalls.h>
#include <Motion/SpeedChanges.h>
#include <Motion/TimedCalls.h>
#include <Physics/Contact2D.h>
#include <Utils/MethodTraits.h>

#include "Entity.h"
#include "ScriptOwners.h"

namespace Thane {
	class Screen;

	class NativeScript
	{
	public:
		virtual ~NativeScript();

		Entity GetEntity() const { return AttachedEntity; }
		Scene* GetScene() const { return AttachedEntity.GetScene(); }

		template<typename T>
		T& GetComponent() const
		{
			return AttachedEntity.GetComponent<T>();
		}

		// Defined in Components.h, after NativeScriptComponent
		template<typename T>
		ScriptHandle<T> GetScript() const;
	protected:
		virtual void OnCreate() {}
		virtual void OnDestroy() {}
		virtual void OnFixedUpdate(float dt) {}
		virtual void OnUpdate(float ts) {}

		virtual void OnContactBegin(const Contact2D& contact) {}
		virtual void OnContactEnd(const Contact2D& contact) {}

		virtual void OnOverlapBegin(const Contact2D& contact) {}
		virtual void OnOverlapEnd(const Contact2D& contact) {}

		virtual void OnNotify(const std::string& name) {}

		// Events are still heard. In OnCreate, not even the first update comes
		void StopUpdates() { SetUpdating(false); }
		void StartUpdates() { SetUpdating(true); }

		// Stops when the script is removed. Keep the result only to stop earlier
		template<typename Event, typename Function>
		Listener Listen(Function function)
		{
			return KeepListener(Events::Listen<Event>([this, function](const Event& event) mutable
			{
				RunSafely([&] { Call(function, event); });
			}));
		}

		template<typename Function>
		Listener Listen(Function function)
		{
			using Event = typename MethodTraits<decltype(GetMethod(function))>::FirstArg;
			static_assert(!std::is_void_v<Event>, "Say which event it hears: Listen<MonsterKilled>(...)");

			return Listen<Event>(function);
		}

		template<typename Function>
		Listener Listen(const std::string& action, ActionMoment moment, Function function)
		{
			return KeepListener(Actions::Listen({ action }, moment, [this, function](const ActionEvent& event) mutable
			{
				RunSafely([&] { Call(function, event); });
			}));
		}

		TimeHandle ChangeSpeed(float speed, const SpeedOptions& options = {});

		TimeHandle After(float seconds, const std::function<void()>& function, const AfterOptions& options = {});
		TimeHandle Every(float seconds, const std::function<void()>& function, const EveryOptions& options = {});
		TimeHandle Animate(const std::function<void(float)>& function, const AnimateOptions& options);

		template<typename Component, typename T>
		TimeHandle AnimateValue(const Entity& entity, T Component::* field, const std::type_identity_t<T>& to, const AnimateValueOptions<std::type_identity_t<T>>& options)
		{
			return StartOwn(MotionCalls::AnimateValue, [&](TimedCalls& calls) { return calls.AnimateValue(entity, field, to, options, GetAsOwner()); });
		}

		TimeHandle MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options);
		TimeHandle MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options);
		TimeHandle Follow(const Entity& entity, const Entity& target, const FollowOptions& options);

		Sequence StartSequence(const SequenceOptions& options = {});

		Talk StartDialogue(const std::string& name, const TalkOptions& options = {});
		Talk StartDialogue(const Ref<Dialogue>& dialogue, const TalkOptions& options = {});

		Screen& AddScreen(const std::string& name = {});

	private:
		template<typename Function>
		static auto GetMethod(Function function)
		{
			if constexpr (std::is_member_function_pointer_v<Function>)
				return function;
			else
				return &Function::operator();
		}

		template<typename Function, typename Event>
		void Call(Function& function, const Event& event)
		{
			if constexpr (std::is_member_function_pointer_v<Function>)
			{
				auto* script = static_cast<typename MethodTraits<Function>::Class*>(this);
				if constexpr (std::is_invocable_v<Function, decltype(script), const Event&>)
					(script->*function)(event);
				else
					(script->*function)();
			}
			else if constexpr (std::is_invocable_v<Function, const Event&>)
				function(event);
			else
				function();
		}

		const Ref<ScriptOwner>& GetAsOwner();
		std::string GetFullName() const;

		void SetUpdating(bool updating);

		Listener KeepListener(Listener listener);
		void RunSafely(const std::function<void()>& run);

		Scene* GetSceneToStartIn(const char* call, const char* advice) const;
		TimeHandle StartOwn(const char* call, const std::function<TimeHandle(TimedCalls&)>& start);
		void WarnAboutTooManyTimers();

		Entity AttachedEntity;
		std::string_view m_TypeName;
		std::vector<Listener> m_Listeners;
		Ref<ScriptOwner> m_AsOwner;
		Ref<Screen> m_ScreenNotShown;
		bool m_IsCreated = false;
		bool m_IsRemoved = false;

		uint64_t m_StartOrder = 0;
		bool m_HasUpdate = true;
		bool m_HasFixedUpdate = true;
		bool m_IsUpdating = true;
		HeardMoments m_KeptMoments;

		static constexpr size_t s_MostTimers = 1000;
		size_t m_TimersUntilCount = s_MostTimers + 1;
		bool m_HasWarnedAboutTimers = false;

		friend class LifelongListener;
		friend class PhysicsWorld2D;
		friend class RunningScript;
		friend class Scene;
		friend class ScriptOwners;
		friend class ScriptTypes;

		friend struct NativeScriptComponent;
		friend struct ScriptOwner;
	};

}

