#pragma once

#include "gpu/GpuContext.h"
#include "gpu/RenderTarget.h"

namespace ue {
    struct FrameContext {
        VkCommandBuffer cmd;
        RenderTarget& color;
        RenderTarget& depth;
        float time;
    };

    class RenderMethod {
        public:
            virtual ~RenderMethod() = default;

            virtual void onTargetChanged(RenderTarget&, RenderTarget&) {}
            virtual void record(const FrameContext& frame) = 0;
            virtual const char* name() const = 0;
    };
}
