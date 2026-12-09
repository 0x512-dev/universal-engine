#pragma once

#include "gpu/GpuContext.h"
#include "gpu/RenderTarget.h"

#include <array>
#include <optional>
#include <vector>
#include <cstdint>

namespace ue {
    struct FrameTime {
        float time = 0.0f;
        float delta = 0.0f;
    };

    class Renderer {
        public:
            explicit Renderer(GpuContext& gpu);
            ~Renderer();

            Renderer(const Renderer&) = delete;
            Renderer& operator=(const Renderer&) = delete;

            void requestRecreate() { needsRecreate = true; }

            void DrawFrame();

        private:
            void createCommandPool();
            void createCommandBuffers();
            void createSyncObjects();
            void destroySyncObjects();
            void createSceneTarget();
            bool recreate();
            void createQueryPool();

            void createComputePipeline();
            void updateDescriptor();
            void recordCompute(VkCommandBuffer cmd);
            void recordBlit(VkCommandBuffer cmd, VkImage swapchainImage);
            void transitionImage(VkCommandBuffer cmd, VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout, VkAccessFlags srcAccess, VkAccessFlags dstAccess, VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage);

            static constexpr uint32_t framesInFlight = 2;
            static constexpr uint32_t passCount = 2;
            static constexpr uint32_t queriesPerFrame = passCount + 1;

            GpuContext& gpu;
            VkDevice device = VK_NULL_HANDLE;

            std::optional<RenderTarget> sceneTarget;
            bool needsRecreate = false;

            void updateTime();

            FrameTime frameTime;
            Uint64 startCounter = 0;
            Uint64 lastCounter = 0;

            VkDescriptorSetLayout descriptorLayout = VK_NULL_HANDLE;
            VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
            VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
            VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
            VkPipeline pipeline = VK_NULL_HANDLE;

            VkCommandPool commandPool = VK_NULL_HANDLE;
            std::vector<VkCommandBuffer> commandBuffers;

            std::vector<VkSemaphore> imageAvailable;
            std::vector<VkSemaphore> renderFinished;
            std::vector<VkFence> inFlight;
            uint32_t currentFrame = 0;

            VkQueryPool queryPool = VK_NULL_HANDLE;
            float timestampPeriod = 0.0f;
            uint64_t framesRendered = 0;

            std::array<double, passCount> gpuMsSum{};
            uint32_t gpuSamples = 0;
            Uint32 lastReport = 0;
    };
}