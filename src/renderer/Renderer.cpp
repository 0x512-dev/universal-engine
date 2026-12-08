#include "renderer/Renderer.h"

#include <stdexcept>
#include <iostream>
#include <string>

namespace ue {
    Renderer::Renderer(GpuContext& gpu) : gpu(gpu), device(gpu.getDevice()) {
        VkExtent2D extent = gpu.getSwapchainExtent();
        sceneTarget = createRenderTarget(extent.width / 2, extent.height / 2);

        createCommandPool();
        createCommandBuffers();
        createSyncObjects();
        createQueryPool();

        std::cout << "Renderer OK, swapchain images: " << gpu.getSwapchainImages().size() << "\n";
    }

    Renderer::~Renderer() {
        vkDeviceWaitIdle(device);

        destroyRenderTarget(sceneTarget);

        for (VkSemaphore s : imageAvailable)
            vkDestroySemaphore(device, s, nullptr);

        for (VkSemaphore s : renderFinished)
            vkDestroySemaphore(device, s, nullptr);

        for (VkFence f : inFlight)
            vkDestroyFence(device, f, nullptr);

        vkDestroyQueryPool(device, queryPool, nullptr);
        vkDestroyCommandPool(device, commandPool, nullptr);
    }

    void Renderer::createCommandPool() {
        VkCommandPoolCreateInfo info{};

        info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        info.queueFamilyIndex = gpu.getGraphicsFamily();

        VkResult result = vkCreateCommandPool(device, &info, nullptr, &commandPool);

        if (result != VK_SUCCESS) {
            throw std::runtime_error("vkCreateCommandPool failed, code: " + std::to_string(static_cast<int>(result)));
        }
    }

    void Renderer::createCommandBuffers() {
        commandBuffers.resize(framesInFlight);

        VkCommandBufferAllocateInfo info{};
        
        info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        info.commandPool = commandPool;
        info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        info.commandBufferCount = static_cast<uint32_t>(commandBuffers.size());

        if (vkAllocateCommandBuffers(device, &info, commandBuffers.data()) != VK_SUCCESS) {
            throw std::runtime_error("vkAllocateCommandBuffers failed");
        }
    }

    void Renderer::createSyncObjects() {
        imageAvailable.resize(framesInFlight);
        renderFinished.resize(gpu.getSwapchainImages().size());
        inFlight.resize(framesInFlight);

        VkSemaphoreCreateInfo semaphoreInfo{};

        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fenceInfo{};

        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        for (uint32_t i = 0; i < framesInFlight; i++) {
            if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &imageAvailable[i]) != VK_SUCCESS || vkCreateFence(device, &fenceInfo, nullptr, &inFlight[i]) != VK_SUCCESS) {
                throw std::runtime_error("failed to create frame sync objects");
            }
        }

        for (size_t i = 0; i < renderFinished.size(); ++i) {
            if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &renderFinished[i]) != VK_SUCCESS) {
                throw std::runtime_error("failed to create renderFinished semaphore");
            }
        }
    }

    void Renderer::DrawFrame() {
        VkSwapchainKHR swapchain = gpu.getSwapchain();

        vkWaitForFences(device, 1, &inFlight[currentFrame], VK_TRUE, UINT64_MAX);
        
        vkResetCommandBuffer(commandBuffers[currentFrame], 0);
        
        uint32_t imageIndex = 0;

        VkResult acquire = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, imageAvailable[currentFrame], VK_NULL_HANDLE, &imageIndex);

        if (acquire == VK_ERROR_OUT_OF_DATE_KHR) {
            return;
        }

        if (acquire != VK_SUCCESS && acquire != VK_SUBOPTIMAL_KHR) {
            throw std::runtime_error("vkAcquireNextImageKHR failed, code: " + std::to_string(static_cast<int>(acquire)));
        }

        uint32_t firstQuery = currentFrame * 2;

        if (framesRendered >= framesInFlight) {
            uint64_t timestamps[2] = {};

            VkResult queryResult = vkGetQueryPoolResults(device, queryPool, firstQuery, 2, sizeof(timestamps), timestamps, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);

            if (queryResult == VK_SUCCESS) {
                gpuMsSum += static_cast<double>(timestamps[1] - timestamps[0]) * timestampPeriod / 1000000.0f;
                gpuSamples++;
            }
        }

        Uint32 now = SDL_GetTicks();

        if (now - lastReport >= 1000 && gpuSamples > 0) {
            std::cout << "GPU: " << gpuMsSum / gpuSamples << "ms\n";

            gpuMsSum = 0.0f;
            gpuSamples = 0;
            lastReport = now;
        }

        VkCommandBufferBeginInfo beginInfo{};

        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

        vkResetFences(device, 1, &inFlight[currentFrame]);

        vkBeginCommandBuffer(commandBuffers[currentFrame], &beginInfo);

        vkCmdResetQueryPool(commandBuffers[currentFrame], queryPool, firstQuery, 2);
        vkCmdWriteTimestamp(commandBuffers[currentFrame], VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queryPool, firstQuery);

        recordClear(commandBuffers[currentFrame], gpu.getSwapchainImages()[imageIndex]);

        vkCmdWriteTimestamp(commandBuffers[currentFrame], VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queryPool, firstQuery + 1);

        vkEndCommandBuffer(commandBuffers[currentFrame]);
        
        VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;

        VkSubmitInfo submit{};

        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &imageAvailable[currentFrame];
        submit.pWaitDstStageMask = &waitStage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &commandBuffers[currentFrame];
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &renderFinished[imageIndex];

        VkResult submitResult = vkQueueSubmit(gpu.getGraphicsQueue(), 1, &submit, inFlight[currentFrame]);

        if (submitResult != VK_SUCCESS) {
            throw std::runtime_error("vkQueueSubmit failed, code: " + std::to_string(static_cast<int>(submitResult)));
        }

        VkPresentInfoKHR present{};

        present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &renderFinished[imageIndex];
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain;
        present.pImageIndices = &imageIndex;

        vkQueuePresentKHR(gpu.getPresentQueue(), &present);

        currentFrame = (currentFrame + 1) % framesInFlight;

        framesRendered++;
    }

    void Renderer::recordClear(VkCommandBuffer cmd, VkImage image) {
        VkImageSubresourceRange range{};

        range.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        range.levelCount = 1;
        range.layerCount = 1;

        VkImageMemoryBarrier toClear{};

        toClear.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toClear.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        toClear.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toClear.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toClear.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toClear.image = image;
        toClear.subresourceRange = range;
        toClear.srcAccessMask = 0;
        toClear.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toClear);

        VkClearColorValue color = {{0.25f, 0.5f, 0.75f, 1.0f}};

        vkCmdClearColorImage(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &color, 1, &range);

        VkImageMemoryBarrier toPresent{};

        toPresent.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        toPresent.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toPresent.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toPresent.image = image;
        toPresent.subresourceRange = range;
        toPresent.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        toPresent.dstAccessMask = 0;

        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &toPresent);
    }

    void Renderer::createQueryPool() {
        VkPhysicalDevice physicalDevice = gpu.getPhysicalDevice();

        VkPhysicalDeviceProperties props{};

        vkGetPhysicalDeviceProperties(physicalDevice, &props);

        timestampPeriod = props.limits.timestampPeriod;

        uint32_t familyCount = 0;

        vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, nullptr);

        std::vector<VkQueueFamilyProperties> families(familyCount);

        vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, families.data());

        if (families[gpu.getGraphicsFamily()].timestampValidBits == 0) {
            throw std::runtime_error("graphics queue does not support timestamps");
        }

        VkQueryPoolCreateInfo info{};

        info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        info.queryType = VK_QUERY_TYPE_TIMESTAMP;
        info.queryCount = framesInFlight * 2;

        if (vkCreateQueryPool(device, &info, nullptr, &queryPool) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateQueryPool failed");
        }
    }

    Renderer::RenderTarget Renderer::createRenderTarget(uint32_t width, uint32_t height) {
        RenderTarget target;

        target.width = width;
        target.height = height;

        VkImageCreateInfo info{};

        info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = gpu.getSwapchainFormat();
        info.extent = {width, height, 1};
        info.mipLevels = 1;
        info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.tiling = VK_IMAGE_TILING_OPTIMAL;
        info.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

        if (vkCreateImage(device, &info, nullptr, &target.image) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateImage failed");
        }

        VkMemoryRequirements requirements {};

        vkGetImageMemoryRequirements(device, target.image, &requirements);

        VkMemoryAllocateInfo alloc {};

        alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        alloc.allocationSize = requirements.size;
        alloc.memoryTypeIndex = gpu.findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

        if (vkAllocateMemory(device, &alloc, nullptr, &target.memory) != VK_SUCCESS) {
            throw std::runtime_error("vkAllocateMemory failed");
        }

        vkBindImageMemory(device, target.image, target.memory, 0);

        return target;
    }

    void Renderer::destroyRenderTarget(RenderTarget& target) {
        if (target.image != VK_NULL_HANDLE) {
            vkDestroyImage(device, target.image, nullptr);
        }

        if (target.memory != VK_NULL_HANDLE) {
            vkFreeMemory(device, target.memory, nullptr);
        }

        target = RenderTarget{};
    }
}
