#pragma once

#include "gpu/GpuContext.h"

#include <vector>
#include <cstdint>

namespace ue {
    class Renderer {
        public:
            explicit Renderer(GpuContext& gpu);
            ~Renderer();

            Renderer(const Renderer&) = delete;
            Renderer& operator=(const Renderer&) = delete;

            void DrawFrame();

        private:
            struct RenderTarget {
                VkImage image = VK_NULL_HANDLE;
                VkDeviceMemory memory = VK_NULL_HANDLE;
                uint32_t width = 0;
                uint32_t height = 0;
            };

            RenderTarget createRenderTarget(uint32_t width, uint32_t height);
            void destroyRenderTarget(RenderTarget& target);

            void createCommandPool();
            void createCommandBuffers();
            void createSyncObjects();
            void createQueryPool();
            void recordClear(VkCommandBuffer cmd, VkImage image);

            static constexpr uint32_t framesInFlight = 2;

            GpuContext& gpu;
            VkDevice device = VK_NULL_HANDLE;

            RenderTarget sceneTarget;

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