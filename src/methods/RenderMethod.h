#pragma once

#include "gpu/GpuContext.h"
#include "gpu/RenderTarget.h"

namespace ue {
    struct RenderRegion {
        uint32_t x;
        uint32_t y;
        uint32_t width;
        uint32_t height;
    };
    
    struct FrameContext {
        VkCommandBuffer cmd;
        RenderTarget& color;
        RenderTarget& depth;
        float time;
        RenderRegion region;
    };

    class RenderMethod {
        public:
            virtual ~RenderMethod() = default;

            virtual void onTargetChanged(RenderTarget&, RenderTarget&) {}
            virtual void record(const FrameContext& frame) = 0;
        
            virtual const char* name() const = 0;
    };
}
