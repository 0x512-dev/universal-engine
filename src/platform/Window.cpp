#include "platform/Window.h"

#include <stdexcept>
#include <iostream>

namespace ue {
    Window::Window(int width, int height, const std::string& title) {
        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
        }
        
        SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");

        window = SDL_CreateWindow(
            title.c_str(),
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            width, height,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN
        );
        
        if (window == nullptr) {
            SDL_Quit();
            throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
        }
    }

    Window::~Window() {
        if (window != nullptr) {
            SDL_DestroyWindow(window);
        }
        SDL_Quit();
    }

    bool Window::pollEvents() {
        SDL_Event event;

        state.lookX = 0.0f;
        state.lookY = 0.0f;
        
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window, &width, &height);

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) 
                return false;
            
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) 
                return false;
            
            if (event.type == SDL_APP_WILLENTERBACKGROUND)
                active = false;

            if (event.type == SDL_APP_DIDENTERFOREGROUND)
                active = true;

            // real touches (multi-touch)
            if (event.type == SDL_FINGERDOWN)
                pointerDown(event.tfinger.fingerId, event.tfinger.x, event.tfinger.y);

            if (event.type == SDL_FINGERMOTION)
                pointerMove(event.tfinger.fingerId, event.tfinger.x, event.tfinger.y);

            if (event.type == SDL_FINGERUP)
                pointerUp(event.tfinger.fingerId);

            // real mouse (Termux:X11 may send touches as a mouse)
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.which != SDL_TOUCH_MOUSEID)
                pointerDown(-1, static_cast<float>(event.button.x) / width, static_cast<float>(event.button.y) / height);

            if (event.type == SDL_MOUSEMOTION && event.motion.which != SDL_TOUCH_MOUSEID)
                pointerMove(-1, static_cast<float>(event.motion.x) / width, static_cast<float>(event.motion.y) / height);

            if (event.type == SDL_MOUSEBUTTONUP && event.button.which != SDL_TOUCH_MOUSEID)
                pointerUp(-1);
        }

        state.moveX = 0.0f;
        state.moveY = 0.0f;

        if (movePointer.down) {
            const float radius = 0.15f;   // full speed at this distance, in screen widths
            float dx = (movePointer.x - movePointer.startX) / radius;
            float dy = (movePointer.y - movePointer.startY) * height / width / radius;

            state.moveX = SDL_max(-1.0f, SDL_min(1.0f, dx));
            state.moveY = -SDL_max(-1.0f, SDL_min(1.0f, dy));
        }

        return true;
    }

    void Window::pointerDown(SDL_FingerID id, float x, float y) {
        Pointer& pointer = x < 0.5f ? movePointer : lookPointer;

        if (!pointer.down)
            pointer = {true, id, x, y, x, y};
    }

    void Window::pointerMove(SDL_FingerID id, float x, float y) {
        if (movePointer.down && movePointer.id == id) {
            movePointer.x = x;
            movePointer.y = y;
        }

        if (lookPointer.down && lookPointer.id == id) {
            int width = 1;
            int height = 1;
            SDL_GetWindowSize(window, &width, &height);

            state.lookX += x - lookPointer.x;
            state.lookY += (y - lookPointer.y) * height / width;
            lookPointer.x = x;
            lookPointer.y = y;
        }
    }

    void Window::pointerUp(SDL_FingerID id) {
        if (movePointer.down && movePointer.id == id)
            movePointer.down = false;

        if (lookPointer.down && lookPointer.id == id)
            lookPointer.down = false;
    }

    SDL_Window* Window::handle() const {
        return window;
    }
}
