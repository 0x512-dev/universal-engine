#include "gpu/RenderTarget.h"

#include <stdexcept>

namespace ue {
    RenderTarget::RenderTarget(const GpuContext& gpu, uint32_t width, uint32_t height, VkFormat format)
        : device(gpu.getDevice()), width(width), height(height) {
        VkImageCreateInfo info{};

        info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = {width, height, 1};
        info.mipLevels = 1;
        info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.tiling = VK_IMAGE_TILING_OPTIMAL;
        info.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

        if (vkCreateImage(device, &info, nullptr, &image) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateImage failed");
        }

        VkMemoryRequirements requirements{};

        vkGetImageMemoryRequirements(device, image, &requirements);

        VkMemoryAllocateInfo alloc{};

        alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        alloc.allocationSize = requirements.size;
        alloc.memoryTypeIndex = gpu.findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

        if (vkAllocateMemory(device, &alloc, nullptr, &memory) != VK_SUCCESS) {
            destroy();
            throw std::runtime_error("vkAllocateMemory failed");
        }

        if (vkBindImageMemory(device, image, memory, 0) != VK_SUCCESS) {
            destroy();
            throw std::runtime_error("vkBindImageMemory failed");
        }

        VkImageViewCreateInfo viewInfo{};

        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = image;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = format;
        viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

        if (vkCreateImageView(device, &viewInfo, nullptr, &view) != VK_SUCCESS) {
            destroy();
            throw std::runtime_error("vkCreateImageView failed");
        }
    }

    RenderTarget::~RenderTarget() {
        destroy();
    }

    void RenderTarget::destroy() {
        vkDestroyImageView(device, view, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, memory, nullptr);
    }
}
