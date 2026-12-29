#include "src/renderer/Renderer.h"
#include "src/platform/Window.h"
#include "src/gpu/GpuContext.h"
#include "src/input/Controls.h"

#include <algorithm>
#include <cmath>
#include <iostream>

int main(int, char*[]) {
    try {
        ue::Window window(1650, 720, "test");
        ue::GpuContext gpu(window.handle());
        ue::Renderer renderer(gpu);
        
        // joystick size and place, in fractions of the screen height
        ue::JoystickConfig joystick;
        joystick.left = 0.42f;
        joystick.bottom = 0.25f;
        joystick.radius = 0.20f;
        joystick.knobRadius = 0.05f;
        joystick.thickness = 0.01f;

        ue::Controls controls(joystick);

        std::cout << "Vulkan instance OK\n";
        
        bool running = true;

        while (running) {
            running = window.pollEvents();
            
            // always update, so a finger lifted in the background is not lost
            int width = 1;
            int height = 1;
            SDL_GetWindowSize(window.handle(), &width, &height);

            controls.update(window.pointers(), width, height);
            renderer.overlay = controls.overlay();

            if (window.isActive()) {
                const ue::Input& input = controls.input();
                ue::Camera& camera = renderer.camera;

                const float moveSpeed = 3.0f;   // meters per second
                const float lookSpeed = 3.0f;   // radians per screen width

                camera.yaw += input.lookX * lookSpeed;
                camera.pitch = std::clamp(camera.pitch - input.lookY * lookSpeed, -1.4f, 1.4f);

                float step = moveSpeed * renderer.delta();

                camera.x += (std::sin(camera.yaw) * input.moveY + std::cos(camera.yaw) * input.moveX) * step;
                camera.z += (std::cos(camera.yaw) * input.moveY - std::sin(camera.yaw) * input.moveX) * step;

                renderer.DrawFrame();
            } else {
                renderer.requestRecreate();
                SDL_Delay(50);
            }
        }
    } catch (const std::exception& e) {
        std::cout << "ERROR: " << e.what() << "\n";
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Universal Engine", e.what(), nullptr);
        return 1;
    }
    return 0;
}