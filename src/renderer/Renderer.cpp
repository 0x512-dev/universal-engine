#include "renderer/Renderer.h"
#include "gpu/ShaderModule.h"

#include <stdexcept>
#include <iostream>
#include <string>

namespace {
    const uint32_t gradientSpv[] = {
        #include "gradient.comp.inc"
    };
}

namespace {
    struct PushConstants {
        float time;
    };
}

namespace ue {
    Renderer::Renderer(GpuContext& gpu) : gpu(gpu), device(gpu.getDevice()) {
        startCounter = SDL_GetPerformanceCounter();
        lastCounter = startCounter;

        createSceneTarget();
        createCommandPool();
        createCommandBuffers();
        createSyncObjects();
        createQueryPool();

        std::cout << "RenderTarget OK: " << sceneTarget->getWidth() << "x" << sceneTarget->getHeight() << "\n";
        std::cout << "Renderer OK, swapchain images: " << gpu.getSwapchainImages().size() << "\n";

        createComputePipeline();
        updateDescriptor();
    }

    Renderer::~Renderer() {
        vkDeviceWaitIdle(device);

        destroySyncObjects();

        vkDestroyPipeline(device, pipeline, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyDescriptorPool(device, descriptorPool, nullptr);
        vkDestroyDescriptorSetLayout(device, descriptorLayout, nullptr);

        vkDestroyQueryPool(device, queryPool, nullptr);
        vkDestroyCommandPool(device, commandPool, nullptr);
    }

    void Renderer::destroySyncObjects() {
        for (VkSemaphore s : imageAvailable)
            vkDestroySemaphore(device, s, nullptr);

        for (VkSemaphore s : renderFinished)
            vkDestroySemaphore(device, s, nullptr);

        for (VkFence f : inFlight)
            vkDestroyFence(device, f, nullptr);
    }

    void Renderer::createSceneTarget() {
        VkFormatProperties properties{};

        vkGetPhysicalDeviceFormatProperties(gpu.getPhysicalDevice(), gpu.getSwapchainFormat(), &properties);

        if (!(properties.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT)) {
            throw std::runtime_error("swapchain format does not support blit");
        }

        VkExtent2D extent = gpu.getSwapchainExtent();

        sceneTarget.emplace(gpu, extent.width / 2, extent.height / 2, VK_FORMAT_R8G8B8A8_UNORM);
    }

    bool Renderer::recreate() {
        vkDeviceWaitIdle(device);

        if (!gpu.recreateSwapchain()) {
            return false;
        }

        destroySyncObjects();
        createSyncObjects();
        createSceneTarget();
        updateDescriptor();

        needsRecreate = false;
        return true;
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

    void Renderer::updateTime() {
        Uint64 now = SDL_GetPerformanceCounter();
        double frequency = static_cast<double>(SDL_GetPerformanceFrequency());

        frameTime.time = static_cast<float>((now - startCounter) / frequency);
        frameTime.delta = static_cast<float>((now - lastCounter) / frequency);

        if (frameTime.delta > 0.1f) {
            frameTime.delta = 0.1f;
        }

        lastCounter = now;
    }

    void Renderer::DrawFrame() {
        updateTime();

        if (needsRecreate && !recreate()) {
            SDL_Delay(50);
            return;
        }

        VkSwapchainKHR swapchain = gpu.getSwapchain();

        vkWaitForFences(device, 1, &inFlight[currentFrame], VK_TRUE, UINT64_MAX);
        
        vkResetCommandBuffer(commandBuffers[currentFrame], 0);
        
        uint32_t imageIndex = 0;

        VkResult acquire = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, imageAvailable[currentFrame], VK_NULL_HANDLE, &imageIndex);

        if (acquire == VK_ERROR_OUT_OF_DATE_KHR || acquire == VK_ERROR_SURFACE_LOST_KHR) {
            needsRecreate = true;
            return;
        }

        if (acquire != VK_SUCCESS && acquire != VK_SUBOPTIMAL_KHR) {
            throw std::runtime_error("vkAcquireNextImageKHR failed, code: " + std::to_string(static_cast<int>(acquire)));
        }

        uint32_t firstQuery = currentFrame * queriesPerFrame;

        if (framesRendered >= framesInFlight) {
            uint64_t timestamps[queriesPerFrame] = {};

            VkResult queryResult = vkGetQueryPoolResults(device, queryPool, firstQuery, queriesPerFrame, sizeof(timestamps), timestamps, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);

            if (queryResult == VK_SUCCESS) {
                for (uint32_t i = 0; i < passCount; i++) {
                    gpuMsSum[i] += static_cast<double>(timestamps[i + 1] - timestamps[i]) * timestampPeriod / 1000000.0;
                }

                gpuSamples++;
            }
        }

        Uint32 now = SDL_GetTicks();

        if (now - lastReport >= 1000 && gpuSamples > 0) {
            double clearMs = gpuMsSum[0] / gpuSamples;
            double blitMs = gpuMsSum[1] / gpuSamples;

            std::cout << "GPU: clear " << clearMs << " ms, blit " << blitMs << " ms, total " << clearMs + blitMs << " ms\n";

            gpuMsSum.fill(0.0);
            gpuSamples = 0;
            lastReport = now;
        }

        VkCommandBufferBeginInfo beginInfo{};

        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

        vkResetFences(device, 1, &inFlight[currentFrame]);

        vkBeginCommandBuffer(commandBuffers[currentFrame], &beginInfo);

        vkCmdResetQueryPool(commandBuffers[currentFrame], queryPool, firstQuery, queriesPerFrame);
        vkCmdWriteTimestamp(commandBuffers[currentFrame], VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queryPool, firstQuery);

        recordCompute(commandBuffers[currentFrame]);
        vkCmdWriteTimestamp(commandBuffers[currentFrame], VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queryPool, firstQuery + 1);

        recordBlit(commandBuffers[currentFrame], gpu.getSwapchainImages()[imageIndex]);

        vkCmdWriteTimestamp(commandBuffers[currentFrame], VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queryPool, firstQuery + 2);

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

        VkResult presentResult = vkQueuePresentKHR(gpu.getPresentQueue(), &present);

        if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR || presentResult == VK_ERROR_SURFACE_LOST_KHR) {
            needsRecreate = true;
        } else if (presentResult != VK_SUCCESS) {
            throw std::runtime_error("vkQueuePresentKHR failed, code: " + std::to_string(static_cast<int>(presentResult)));
        }

        currentFrame = (currentFrame + 1) % framesInFlight;

        framesRendered++;
    }

    void Renderer::transitionImage(VkCommandBuffer cmd, VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout, VkAccessFlags srcAccess, VkAccessFlags dstAccess, VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage) {
        VkImageMemoryBarrier barrier{};

        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = oldLayout;
        barrier.newLayout = newLayout;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = image;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        barrier.srcAccessMask = srcAccess;
        barrier.dstAccessMask = dstAccess;

        vkCmdPipelineBarrier(cmd, srcStage, dstStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    }

    void Renderer::recordCompute(VkCommandBuffer cmd) {
        VkImage image = sceneTarget->getImage();

        transitionImage(cmd, image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0, VK_ACCESS_SHADER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipelineLayout, 0, 1, &descriptorSet, 0, nullptr);

        PushConstants push{frameTime.time};

        vkCmdPushConstants(cmd, pipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);

        uint32_t groupsX = (sceneTarget->getWidth() + 7) / 8;
        uint32_t groupsY = (sceneTarget->getHeight() + 7) / 8;

        vkCmdDispatch(cmd, groupsX, groupsY, 1);

        transitionImage(cmd, image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    }

    void Renderer::createComputePipeline() {
        VkDescriptorSetLayoutBinding binding{};

        binding.binding = 0;
        binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        binding.descriptorCount = 1;
        binding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

        VkDescriptorSetLayoutCreateInfo layoutInfo{};

        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = 1;
        layoutInfo.pBindings = &binding;

        if (vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, &descriptorLayout) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateDescriptorSetLayout failed");
        }

        VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1};

        VkDescriptorPoolCreateInfo poolInfo{};

        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.maxSets = 1;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &poolSize;

        if (vkCreateDescriptorPool(device, &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateDescriptorPool failed");
        }

        VkDescriptorSetAllocateInfo allocInfo{};

        allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool = descriptorPool;
        allocInfo.descriptorSetCount = 1;
        allocInfo.pSetLayouts = &descriptorLayout;

        if (vkAllocateDescriptorSets(device, &allocInfo, &descriptorSet) != VK_SUCCESS) {
            throw std::runtime_error("vkAllocateDescriptorSets failed");
        }

        VkPipelineLayoutCreateInfo pipelineLayoutInfo{};

        pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipelineLayoutInfo.setLayoutCount = 1;
        pipelineLayoutInfo.pSetLayouts = &descriptorLayout;

        VkPushConstantRange pushRange{};

        pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        pushRange.offset = 0;
        pushRange.size = sizeof(PushConstants);

        pipelineLayoutInfo.pushConstantRangeCount = 1;
        pipelineLayoutInfo.pPushConstantRanges = &pushRange;

        if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS) {
            throw std::runtime_error("vkCreatePipelineLayout failed");
        }

        ShaderModule shader(gpu, gradientSpv, sizeof(gradientSpv));

        VkComputePipelineCreateInfo pipelineInfo{};

        pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        pipelineInfo.layout = pipelineLayout;
        pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        pipelineInfo.stage.module = shader.get();
        pipelineInfo.stage.pName = "main";

        if (vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateComputePipelines failed");
        }
    }

    void Renderer::updateDescriptor() {
        VkDescriptorImageInfo imageInfo{};

        imageInfo.imageView = sceneTarget->getView();
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

        VkWriteDescriptorSet write{};

        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = descriptorSet;
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        write.pImageInfo = &imageInfo;

        vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
    }

    void Renderer::recordBlit(VkCommandBuffer cmd, VkImage swapchainImage) {
        transitionImage(cmd, swapchainImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

        VkExtent2D screen = gpu.getSwapchainExtent();

        VkImageBlit blit{};

        blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        blit.srcOffsets[1] = {static_cast<int32_t>(sceneTarget->getWidth()), static_cast<int32_t>(sceneTarget->getHeight()), 1};

        blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        blit.dstOffsets[1] = {static_cast<int32_t>(screen.width), static_cast<int32_t>(screen.height), 1};

        vkCmdBlitImage(cmd, sceneTarget->getImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, swapchainImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);

        transitionImage(cmd, swapchainImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_ACCESS_TRANSFER_WRITE_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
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
        info.queryCount = framesInFlight * queriesPerFrame;

        if (vkCreateQueryPool(device, &info, nullptr, &queryPool) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateQueryPool failed");
        }
    }
}