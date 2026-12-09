#include "src/renderer/Renderer.h"
#include "src/platform/Window.h"
#include "src/gpu/GpuContext.h"

#include <iostream>

int main(int, char*[]) {
    try {
        ue::Window window(720, 1650, "test");
        ue::GpuContext gpu(window.handle());
        ue::Renderer renderer(gpu);
        
        std::cout << "Vulkan instance OK\n";
        
        bool running = true;

        while (running) {
            running = window.pollEvents();
            
            if (window.isActive()) {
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