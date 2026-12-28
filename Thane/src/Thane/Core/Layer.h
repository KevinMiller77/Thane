#pragma once
#include <functional>
#include <string>

#include <Core/Input.h>
#include <Core/ThaneInternal.h>
#include <Dialogue/Talk.h>
#include <Events/Event.h>
#include <Motion/TaskOwner.h>
#include <Storage/Variables.h>

namespace Thane {
	class Layer : protected TaskOwner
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
		void RunImGuiRender();
		void HearPlatformEvent(Event& event);

	protected:
		void AddQuestion(const std::string& name, const std::function<Variables::Value(const Talk& talk)>& question);

		std::string name;

	private:
		void RunAsOwner(TaskKind kind, const char* call, const std::function<void(TimedCalls& calls, const SequenceOwner& owner)>& start) override;
		bool IsOnOrReport(const char* call) const;

		TimedCalls m_TimedCalls;
		double m_SecondsPlayed = 0.0;

		bool m_IsOn = false;
		bool m_WasOn = false;
	};

}