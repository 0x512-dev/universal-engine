#pragma once

#include "gpu/GpuContext.h"
#include "gpu/RenderTarget.h"

namespace ue {
    struct FrameContent {
        VkCommandBuffer cmd;
        RenderTarget& color;
        float time;
    };

    class RenderMethod {
        public:
            virtual RenderMethod() = delete;
            virtual void record(const FrameContent& frame) = 0;
            const char* name() const = 0;
    };
}