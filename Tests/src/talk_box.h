#pragma once

#include <string>

#include <Thane.h>

#include "app_frame.h"

// Writes down what the game hears of its talks
struct TalkBox {
    std::string Heard;
    Thane::Talk Last;

    Thane::Listener OnStarted = Thane::Events::Listen<Thane::DialogueStarted>([this](const Thane::DialogueStarted&) { Heard += "start "; });

    Thane::Listener OnSaid = Thane::Events::Listen<Thane::DialogueSaid>([this](const Thane::DialogueSaid& said) {
        Last = said.Talk;
        Heard += (said.Line.Speaker.empty() ? "" : said.Line.Speaker + ":") + said.Line.Words.Get() + " ";
        for (const Thane::TalkAnswer& answer : said.Answers)
            Heard += (answer.CanBePicked ? "?" : "-") + answer.Words.Get() + answer.Reason.Get() + " ";
    });

    Thane::Listener OnEnded = Thane::Events::Listen<Thane::DialogueEnded>([this](const Thane::DialogueEnded& ended) { Heard += ended.WasStopped ? "stopped " : "end "; });
};

inline void RunTalkFrame() {
    constexpr float frame = 1.0f / 60.0f;
    RunAppFrame(frame, frame, 1, [](float) {});
}
