#pragma once

#include <cstdint>

namespace ue {
    // raw touch, position is 0..1 of the window
    struct PointerEvent {
        enum class Type { Down, Move, Up };

        Type type;
        int64_t id;
        float x;
        float y;
    };

    // what the camera and the game read
    struct Input {
        float moveX = 0.0f;   // joystick, -1..1
        float moveY = 0.0f;   // forward is positive
        float lookX = 0.0f;   // drag since last frame, in screen widths
        float lookY = 0.0f;
    };
}
