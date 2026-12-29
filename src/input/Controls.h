#pragma once

#include "input/Input.h"
#include "methods/RenderMethod.h"

#include <vector>

namespace ue {
    // all sizes are fractions of the screen height
    struct JoystickConfig {
        float left = 0.30f;         // center: distance from the left edge
        float bottom = 0.28f;       // center: distance from the bottom edge
        float radius = 0.18f;       // outer ring
        float knobRadius = 0.065f;
        float thickness = 0.012f;   // ring line
        float deadZone = 0.10f;     // part of radius
    };

    class Controls {
        public:
            explicit Controls(const JoystickConfig& joystick) : config(joystick) {}

            void update(const std::vector<PointerEvent>& events, int width, int height);

            const Input& input() const { return state; }
            const OverlayState& overlay() const { return visual; }

        private:
            struct Pointer {
                bool down = false;
                int64_t id = 0;
                float x = 0.0f;   // in screen heights, from the top left
                float y = 0.0f;
            };

            JoystickConfig config;
            Pointer stick;
            Pointer look;
            Input state;
            OverlayState visual;
    };
}
