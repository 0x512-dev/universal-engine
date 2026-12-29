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
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN | SDL_WINDOW_FULLSCREEN_DESKTOP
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

        events.clear();

        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window, &width, &height);

        using Type = PointerEvent::Type;

        auto finger = [&](Type type, const SDL_TouchFingerEvent& touch) {
            events.push_back({type, touch.fingerId, touch.x, touch.y});
        };

        auto mouse = [&](Type type, int x, int y) {
            events.push_back({type, -1, static_cast<float>(x) / width, static_cast<float>(y) / height});
        };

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
                finger(Type::Down, event.tfinger);

            if (event.type == SDL_FINGERMOTION)
                finger(Type::Move, event.tfinger);

            if (event.type == SDL_FINGERUP)
                finger(Type::Up, event.tfinger);

            // real mouse (Termux:X11 may send touches as a mouse)
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.which != SDL_TOUCH_MOUSEID)
                mouse(Type::Down, event.button.x, event.button.y);

            if (event.type == SDL_MOUSEMOTION && event.motion.which != SDL_TOUCH_MOUSEID)
                mouse(Type::Move, event.motion.x, event.motion.y);

            if (event.type == SDL_MOUSEBUTTONUP && event.button.which != SDL_TOUCH_MOUSEID)
                mouse(Type::Up, event.button.x, event.button.y);
        }

        return true;
    }

    SDL_Window* Window::handle() const {
        return window;
    }
}
