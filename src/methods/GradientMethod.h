#pragma once

#include "methods/RenderMethod.h"

namespace ue {
    class GradientMethod : public RenderMethod {
        public:
            explicit GradientMethod(const GpuContext& gpu);
            ~GradientMethod() override;

            GradientMethod(const GradientMethod&) = delete;
            GradientMethod& operator=(const GradientMethod&) = delete;

            void onTargetChanged(RenderTarget& color, RenderTarget& depth) override;
            void record(const FrameContext& frame) override;
            const char* name() const override { return "gradient"; }

        private:
            VkDevice device = VK_NULL_HANDLE;

            VkDescriptorSetLayout descriptorLayout = VK_NULL_HANDLE;
            VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
            VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
            VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
            VkPipeline pipeline = VK_NULL_HANDLE;
    };
}
