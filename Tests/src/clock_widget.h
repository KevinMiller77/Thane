#pragma once

#include <Thane.h>

struct Clock : Thane::Widget {
    Thane::Live<int> Asked;
    float Seconds = 0.0f;
    int* Deleted = nullptr;

    Fields( Asked );

    ~Clock() override {
        if (Deleted)
            ++*Deleted;
    }

protected:
    void OnUpdate(float seconds) override { Seconds += seconds; }
};
