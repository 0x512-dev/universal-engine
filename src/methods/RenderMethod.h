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
    
    struct Camera {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float yaw = 0.0f;
        float pitch = 0.0f;
    };

    // joystick picture, in fractions of the screen height
    struct OverlayState {
        float centerX = 0.0f;
        float centerY = 0.0f;
        float knobX = 0.0f;
        float knobY = 0.0f;
        float radius = 0.0f;
        float knobRadius = 0.0f;
        float thickness = 0.0f;
    };

    struct FrameContext {
        VkCommandBuffer cmd;
        RenderTarget& color;
        RenderTarget& depth;
        float time;
        RenderRegion region;
        Camera camera;
        OverlayState overlay;
    };

    class RenderMethod {
        public:
            virtual ~RenderMethod() = default;

            virtual void onTargetChanged(RenderTarget&, RenderTarget&) {}
            virtual void record(const FrameContext& frame) = 0;
        
            virtual const char* name() const = 0;
    };
}
