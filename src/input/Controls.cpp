#include "input/Controls.h"

#include <cmath>

namespace ue {
    void Controls::update(const std::vector<PointerEvent>& events, int width, int height) {
        const float aspect = static_cast<float>(width) / height;
        const float centerX = config.left;
        const float centerY = 1.0f - config.bottom;

        state.lookX = 0.0f;
        state.lookY = 0.0f;

        for (const PointerEvent& event : events) {
            float x = event.x * aspect;
            float y = event.y;

            if (event.type == PointerEvent::Type::Down) {
                // the finger gets its owner here and keeps it until it is lifted
                if (std::hypot(x - centerX, y - centerY) <= config.radius) {
                    if (!stick.down)
                        stick = {true, event.id, x, y};
                } else if (!look.down) {
                    look = {true, event.id, x, y};
                }
            } else if (stick.down && stick.id == event.id) {
                stick.x = x;
                stick.y = y;
                stick.down = event.type != PointerEvent::Type::Up;
            } else if (look.down && look.id == event.id) {
                state.lookX += (x - look.x) / aspect;
                state.lookY += (y - look.y) / aspect;
                look.x = x;
                look.y = y;
                look.down = event.type != PointerEvent::Type::Up;
            }
        }

        float dx = 0.0f;
        float dy = 0.0f;

        if (stick.down) {
            dx = (stick.x - centerX) / config.radius;
            dy = (stick.y - centerY) / config.radius;
        }

        float length = std::hypot(dx, dy);

        // the knob stays on the edge when the finger goes outside
        if (length > 1.0f) {
            dx /= length;
            dy /= length;
            length = 1.0f;
        }

        state.moveX = 0.0f;
        state.moveY = 0.0f;

        if (length > config.deadZone) {
            float strength = (length - config.deadZone) / (1.0f - config.deadZone) / length;
            state.moveX = dx * strength;
            state.moveY = -dy * strength;
        }

        visual = {centerX, centerY, centerX + dx * config.radius, centerY + dy * config.radius,
            config.radius, config.knobRadius, config.thickness};
    }
}
