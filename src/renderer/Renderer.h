#pragma once

#include "gpu/GpuContext.h"

namespace ue {
    class Renderer{
        public:
            explicit Renderer(GpuContext& gpu);

            Renderer(const Renderer&) = delete;
            Renderer& operator = (const Renderer&) = delete;

            void DrawFrame();
        private:
            GpuContext& gpu;
    };
}