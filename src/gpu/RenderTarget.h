#pragma once

#include "gpu/GpuContext.h"

#include <cstdint>

namespace ue {
    class RenderTarget {
        public:
            RenderTarget(const GpuContext& gpu, uint32_t width, uint32_t height, VkFormat format);
            ~RenderTarget();

            RenderTarget(const RenderTarget&) = delete;
            RenderTarget& operator=(const RenderTarget&) = delete;

            VkImage getImage() const { return image; }
            uint32_t getWidth() const { return width; }
            uint32_t getHeight() const { return height; }

            VkImageView getView() const { return view; }
        private:
            void destroy();

            VkDevice device = VK_NULL_HANDLE;
            VkImage image = VK_NULL_HANDLE;
            VkImageView view = VK_NULL_HANDLE;             
            VkDeviceMemory memory = VK_NULL_HANDLE;
            uint32_t width = 0;
            uint32_t height = 0;
    };
}
