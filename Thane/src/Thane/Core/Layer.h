#pragma once
#include <functional>
#include <string>

#include <Core/Input.h>
#include <Core/ThaneInternal.h>
#include <Dialogue/Talk.h>
#include <Events/Event.h>
#include <Motion/MotionCalls.h>
#include <Motion/TimedCalls.h>
#include <Storage/Variables.h>

namespace Thane {
	class Dialogue;

	class Layer
	{
	public:
		Layer(const std::string& name = "Layer") { this->name = name; }
		virtual ~Layer() = default;

		virtual void OnAttach() {}
		virtual void OnDetach() {}
		virtual void OnFixedUpdate(float dt) {}
		virtual void OnUpdate(float ts) {}
		virtual void OnImGuiRender() {}
		virtual void OnPlatformEvent(Event& event) {}

		const std::string& GetName() const { return name; }
		void SetName(const std::string& newName) { name = newName; }

	THANE_INTERNAL:
		void RunAttach();
		void RunDetach();
		void StartFrame();
		void RunFixedUpdate(float dt);
		void RunUpdate(float ts);
		void RunUpdateInPause(float ts);

	protected:
		TimeHandle After(float seconds, const std::function<void()>& function, const AfterOptions& options = {});
		TimeHandle Every(float seconds, const std::function<void()>& function, const EveryOptions& options = {});
		TimeHandle Animate(const std::function<void(float)>& function, const AnimateOptions& options);

		template<typename Component, typename T>
		TimeHandle AnimateValue(const Entity& entity, T Component::* field, const std::type_identity_t<T>& to, const AnimateValueOptions<std::type_identity_t<T>>& options)
		{
			return StartOwn(MotionCalls::AnimateValue, [&](TimedCalls& calls) { return calls.AnimateValue(entity, field, to, options); });
		}

		TimeHandle MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options);
		TimeHandle MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options);
		TimeHandle Follow(const Entity& entity, const Entity& target, const FollowOptions& options);

		Sequence StartSequence(const SequenceOptions& options = {});

		void AddQuestion(const std::string& name, const std::function<Variables::Value(const Talk& talk)>& question);

		Talk StartDialogue(const std::string& name, const TalkOptions& options = {});
		Talk StartDialogue(const Ref<Dialogue>& dialogue, const TalkOptions& options = {});

		std::string name;

	private:
		TimeHandle StartOwn(const char* call, const std::function<TimeHandle(TimedCalls&)>& start);
		bool IsOnOrReport(const char* call) const;

		TimedCalls m_TimedCalls;
		double m_SecondsPlayed = 0.0;

		bool m_IsOn = false;
		bool m_WasOn = false;
	};

}