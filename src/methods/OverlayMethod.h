#pragma once

#include "methods/RenderMethod.h"

namespace ue {
    class OverlayMethod : public RenderMethod {
        public:
            explicit OverlayMethod(const GpuContext& gpu);
            ~OverlayMethod() override;

            OverlayMethod(const OverlayMethod&) = delete;
            OverlayMethod& operator=(const OverlayMethod&) = delete;

            void onTargetChanged(RenderTarget& color, RenderTarget& depth) override;
            void record(const FrameContext& frame) override;
            const char* name() const override { return "overlay"; }

        private:
            VkDevice device = VK_NULL_HANDLE;

            VkDescriptorSetLayout descriptorLayout = VK_NULL_HANDLE;
            VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
            VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
            VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
            VkPipeline pipeline = VK_NULL_HANDLE;
    };
}
