#pragma once

#include <SDL.h>
#include <vulkan/vulkan.h>

#include <vector>
#include <cstdint>
#include <optional>

namespace ue {
    class GpuContext {
        public:
            explicit GpuContext(SDL_Window* window);
            ~GpuContext();

            GpuContext(const GpuContext&) = delete;
            GpuContext& operator=(const GpuContext&) = delete;
        
            void DrawFrame();

        private:
            struct QueueFamilies {
                std::optional<uint32_t> graphics;
                std::optional<uint32_t> present;

                bool complete() const {
                    return graphics.has_value() && present.has_value();
                }
            };

            struct RenderTarget {
                VkImage image = VK_NULL_HANDLE;
                VkDeviceMemory memory = VK_NULL_HANDLE;
                uint32_t width = 0;
                uint32_t height = 0;
            };

            RenderTarget createRenderTarget(uint32_t width, uint32_t height);
            void destroyRenderTarget(RenderTarget& target);
            uint32_t findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags properties) const;

            RenderTarget sceneTarget;

            void createSyncObjects();
            void createQueryPool();

            VkQueryPool queryPool = VK_NULL_HANDLE;
            float timestampPeriod = 0.0f;
            uint64_t framesRendered = 0;

            double gpuMsSum = 0.0;
            uint32_t gpuSamples = 0;
            Uint32 lastReport = 0;

            static constexpr uint32_t framesInFlight = 2;

            std::vector<VkSemaphore> imageAvailable;
            std::vector<VkSemaphore> renderFinished;
            std::vector<VkFence> inFlight;

            uint32_t currentFrame = 0;

            void createInstance(SDL_Window* window);
            void createSurface(SDL_Window* window);
            void createSwapchain(SDL_Window* window);
            void pickPhysicalDevice();
            void createLogicalDevice();
            void createCommandPool();
            void createCommandBuffers();
            void recordClear(VkCommandBuffer cmd, VkImage image);
        
            QueueFamilies findQueueFamilies(VkPhysicalDevice candidate) const;
        
            bool hasSwapchainExtension(VkPhysicalDevice candidate) const;
            bool isSuitable(VkPhysicalDevice candidate) const;

            VkInstance instance = VK_NULL_HANDLE;
            VkSurfaceKHR surface = VK_NULL_HANDLE;
            VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;

            QueueFamilies queueFamilies;

            VkDevice device = VK_NULL_HANDLE;
            VkQueue graphicsQueue = VK_NULL_HANDLE;
            VkQueue presentQueue = VK_NULL_HANDLE;

            VkSwapchainKHR swapchain = VK_NULL_HANDLE;
            VkFormat swapchainFormat = VK_FORMAT_UNDEFINED;
            VkExtent2D swapchainExtent{};

            VkCommandPool commandPool = VK_NULL_HANDLE;
            std::vector<VkCommandBuffer> commandBuffers;
    
            std::vector<VkImage> swapchainImages;
    };
}