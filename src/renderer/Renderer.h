#pragma once

#include "gpu/GpuContext.h"
#include "gpu/RenderTarget.h"

#include <optional>
#include <vector>
#include <cstdint>

namespace ue {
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

            void recordClear(VkCommandBuffer cmd);
            void recordBlit(VkCommandBuffer cmd, VkImage swapchainImage);
            void transitionImage(VkCommandBuffer cmd, VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout, VkAccessFlags srcAccess, VkAccessFlags dstAccess, VkPipelineStageFlags dstStage);

            static constexpr uint32_t framesInFlight = 2;

            GpuContext& gpu;
            VkDevice device = VK_NULL_HANDLE;

            std::optional<RenderTarget> sceneTarget;
            bool needsRecreate = false;

            VkCommandPool commandPool = VK_NULL_HANDLE;
            std::vector<VkCommandBuffer> commandBuffers;

            std::vector<VkSemaphore> imageAvailable;
            std::vector<VkSemaphore> renderFinished;
            std::vector<VkFence> inFlight;
            uint32_t currentFrame = 0;

            VkQueryPool queryPool = VK_NULL_HANDLE;
            float timestampPeriod = 0.0f;
            uint64_t framesRendered = 0;

            double gpuMsSum = 0.0;
            uint32_t gpuSamples = 0;
            Uint32 lastReport = 0;
    };
}