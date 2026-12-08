#include "renderer/Renderer.h"

#include <iostream>

namespace ue {
    Renderer::Renderer(GpuContext& gpu) : gpu(gpu) {
        std::cout << "Renderer OK, swapchain images: " << gpu.getSwapchainImages().size() << "\n";
    }

    void Renderer::DrawFrame() {
        gpu.DrawFrame();
    }
}