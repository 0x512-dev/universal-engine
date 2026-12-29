#pragma once

#include <SDL.h> 
#include <string>

namespace ue {
    struct Input {
        float moveX = 0.0f;   // joystick, -1..1
        float moveY = 0.0f;   // forward is positive
        float lookX = 0.0f;   // drag since last frame, in screen widths
        float lookY = 0.0f;
    };

    class Window {
        public:
            Window(int width, int height, const std::string& title);
            ~Window();

            Window(const Window&) = delete;
            Window& operator=(const Window&) = delete;

            bool pollEvents();
            SDL_Window* handle() const;
            const Input& input() const { return state; }

            bool isActive() const { return active; }   // в public
            bool active = true;                        // в private
        private:
            SDL_Window* window = nullptr;

            void pointerDown(SDL_FingerID id, float x, float y);
            void pointerMove(SDL_FingerID id, float x, float y);
            void pointerUp(SDL_FingerID id);

            struct Pointer {
                bool down = false;
                SDL_FingerID id = 0;
                float startX = 0.0f;
                float startY = 0.0f;
                float x = 0.0f;
                float y = 0.0f;
            };

            Pointer movePointer;   // started on the left half
            Pointer lookPointer;   // started on the right half
            Input state;
    };
}
