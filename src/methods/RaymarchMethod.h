#pragma once

#include "methods/RenderMethod.h"

namespace ue {
    class RaymarchMethod : public RenderMethod {
        public:
            explicit RaymarchMethod(const GpuContext& gpu);
            ~RaymarchMethod() override;

            RaymarchMethod(const RaymarchMethod&) = delete;
            RaymarchMethod& operator=(const RaymarchMethod&) = delete;

            void onTargetChanged(RenderTarget& color, RenderTarget& depth) override;
            void record(const FrameContext& frame) override;
            const char* name() const override { return "raymarch"; }

        private:
            VkDevice device = VK_NULL_HANDLE;

            VkDescriptorSetLayout descriptorLayout = VK_NULL_HANDLE;
            VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
            VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
            VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
            VkPipeline pipeline = VK_NULL_HANDLE;
    };
}
