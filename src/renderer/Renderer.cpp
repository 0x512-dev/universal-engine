#include "renderer/Renderer.h"

namespace ue {
    Renderer::Renderer(GpuContext& gpu) : gpu(gpu) {}

    void Renderer::DrawFrame() {
        gpu.DrawFrame();
    }
}