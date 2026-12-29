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

            bool recreateSwapchain();

            VkPhysicalDevice getPhysicalDevice() const { return physicalDevice; }
            VkDevice getDevice() const { return device; }

            uint32_t getGraphicsFamily() const { return *queueFamilies.graphics; }
            VkQueue getGraphicsQueue() const { return graphicsQueue; }
            VkQueue getPresentQueue() const { return presentQueue; }

            bool isCompositorRotating() const { return compositorRotates; }
            VkSwapchainKHR getSwapchain() const { return swapchain; }
            VkFormat getSwapchainFormat() const { return swapchainFormat; }
            VkExtent2D getSwapchainExtent() const { return swapchainExtent; }
            const std::vector<VkImage>& getSwapchainImages() const { return swapchainImages; }

            uint32_t findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags properties) const;

        private:
            struct QueueFamilies {
                std::optional<uint32_t> graphics;
                std::optional<uint32_t> present;

                bool complete() const {
                    return graphics.has_value() && present.has_value();
                }
            };

            void createInstance(SDL_Window* window);
            void createSurface(SDL_Window* window);
            void createSwapchain(SDL_Window* window);
            void pickPhysicalDevice();
            void createLogicalDevice();

            QueueFamilies findQueueFamilies(VkPhysicalDevice candidate) const;

            bool hasSwapchainExtension(VkPhysicalDevice candidate) const;
            bool isSuitable(VkPhysicalDevice candidate) const;

            SDL_Window* window = nullptr;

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
            bool compositorRotates = false;
            std::vector<VkImage> swapchainImages;
    };
}
