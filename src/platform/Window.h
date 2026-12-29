#pragma once

#include "input/Input.h"

#include <SDL.h> 
#include <string>
#include <vector>

namespace ue {
    class Window {
        public:
            Window(int width, int height, const std::string& title);
            ~Window();

            Window(const Window&) = delete;
            Window& operator=(const Window&) = delete;

            bool pollEvents();
            SDL_Window* handle() const;
            bool isActive() const { return active; }
            // touches collected by the last pollEvents()
            const std::vector<PointerEvent>& pointers() const { return events; }

        private:
            SDL_Window* window = nullptr;
            bool active = true;
            std::vector<PointerEvent> events;
    };
}
