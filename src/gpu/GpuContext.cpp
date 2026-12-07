#include "gpu/GpuContext.h"

#include <SDL2/SDL_vulkan.h>

#include <stdexcept>
#include <algorithm>
#include <iostream>
#include <cstring>
#include <string>
#include <vector>
#include <set>

namespace ue {
    GpuContext::GpuContext(SDL_Window* window) {
        createInstance(window);
        createSurface(window);
        pickPhysicalDevice();
        createLogicalDevice();
        createSwapchain(window);
        sceneTarget = createRenderTarget(swapchainExtent.width / 2, swapchainExtent.height / 2);
        createCommandPool();
        createCommandBuffers();
        createSyncObjects();
        createQueryPool();
    }

    GpuContext::~GpuContext() {
        if (device != VK_NULL_HANDLE) {
            vkDeviceWaitIdle(device);
            destroyRenderTarget(sceneTarget);
        }

        for (VkSemaphore s : imageAvailable) 
            vkDestroySemaphore(device, s, nullptr);
        
        for (VkSemaphore s : renderFinished) 
            vkDestroySemaphore(device, s, nullptr);
        
        for (VkFence f : inFlight) 
            vkDestroyFence(device, f, nullptr);

        if (queryPool != VK_NULL_HANDLE) {
            vkDestroyQueryPool(device, queryPool, nullptr);
        }
        
        if (commandPool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(device, commandPool, nullptr);
        }

        if (swapchain != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(device, swapchain, nullptr);
        }

        if (device != VK_NULL_HANDLE) {
            vkDestroyDevice(device, nullptr);
        }

        if (surface != VK_NULL_HANDLE) {
            vkDestroySurfaceKHR(instance, surface, nullptr);
        }

        if (instance != VK_NULL_HANDLE) {
            vkDestroyInstance(instance, nullptr);
        }
    }

    void GpuContext::createInstance(SDL_Window* window) {
        unsigned int extensionCount = 0;
        
        if (!SDL_Vulkan_GetInstanceExtensions(window, &extensionCount, nullptr)) {
            throw std::runtime_error(std::string("SDL extensions: ") + SDL_GetError());
        }
        
        std::vector<const char*> extensions(extensionCount);
        
        if (!SDL_Vulkan_GetInstanceExtensions(window, &extensionCount, extensions.data())) {
            throw std::runtime_error(std::string("SDL extensions: ") + SDL_GetError());
        }

        VkApplicationInfo appInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        
        appInfo.pApplicationName = "Universal Engine";
        appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
        appInfo.pEngineName = "Universal Engine";
        appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
        appInfo.apiVersion = VK_API_VERSION_1_0;

        VkInstanceCreateInfo createInfo{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        
        createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
        createInfo.ppEnabledExtensionNames = extensions.data();
        createInfo.pApplicationInfo = &appInfo;

        VkResult result = vkCreateInstance(&createInfo, nullptr, &instance);
        
        if (result != VK_SUCCESS) {
            throw std::runtime_error("vkCreateInstance failed, code " + std::to_string(static_cast<int>(result)));
        }
    }

    void GpuContext::createSurface(SDL_Window* window) {
        if (!SDL_Vulkan_CreateSurface(window, instance, &surface)) {
            throw std::runtime_error(std::string("SDL_Vulkan_CreateSurface: ") + SDL_GetError());
        }
    }

    GpuContext::QueueFamilies GpuContext::findQueueFamilies(VkPhysicalDevice candidate) const {
        QueueFamilies result;

        uint32_t count = 0;
        
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, nullptr);
        
        std::vector<VkQueueFamilyProperties> families(count);
   
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, families.data());
        
        for (uint32_t i = 0; i < count; ++i) {
            if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                result.graphics = i;
            }

            VkBool32 presentSupport = VK_FALSE;
            
            vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &presentSupport);
            
            if (presentSupport) {
                result.present = i;
            }

            if (result.complete()) break;
        }
        return result;
    }
    
    bool GpuContext::hasSwapchainExtension(VkPhysicalDevice candidate) const {
        uint32_t count = 0;
        
        vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, nullptr);
        
        std::vector<VkExtensionProperties> available(count);
        
        vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, available.data());

        for (const VkExtensionProperties& ext : available) {
            if (std::strcmp(ext.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) {
                return true;
            }
        }
        return false;
    }

    bool GpuContext::isSuitable(VkPhysicalDevice candidate) const {
        return findQueueFamilies(candidate).complete() && hasSwapchainExtension(candidate);
    }

    void GpuContext::pickPhysicalDevice() {
        uint32_t count = 0;
        
        vkEnumeratePhysicalDevices(instance, &count, nullptr);
        
        if (count == 0) {
            throw std::runtime_error("No Vulkan GPU found");
        }
        
        std::vector<VkPhysicalDevice> devices(count);
        
        vkEnumeratePhysicalDevices(instance, &count, devices.data());

        for (VkPhysicalDevice candidate : devices) {
            if (isSuitable(candidate)) {
                physicalDevice = candidate;
                break;
            }
        }
        
        if (physicalDevice == VK_NULL_HANDLE) {
            throw std::runtime_error("No suitable GPU (graphics + present + swapchain)");
        }
        
        queueFamilies = findQueueFamilies(physicalDevice);
        
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(physicalDevice, &props);
        
        std::cout << "Vulkan GPU: " << props.deviceName << "\n";
    }

    void GpuContext::createLogicalDevice() {
        std::set<uint32_t> uniqueFamilies = {*queueFamilies.graphics, *queueFamilies.present};

        const float priority = 1.0f;

        std::vector<VkDeviceQueueCreateInfo> queueInfos;

        for (uint32_t family : uniqueFamilies) {
            VkDeviceQueueCreateInfo queueInfo{};

            queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            queueInfo.queueFamilyIndex = family;
            queueInfo.queueCount = 1;
            queueInfo.pQueuePriorities = &priority;
            queueInfos.push_back(queueInfo);
        }

        const char* deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

        VkPhysicalDeviceFeatures features{};

        VkDeviceCreateInfo createInfo{};

        createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueInfos.size());
        createInfo.pQueueCreateInfos = queueInfos.data();
        createInfo.pEnabledFeatures = &features;
        createInfo.enabledExtensionCount = 1;
        createInfo.ppEnabledExtensionNames = deviceExtensions;

        VkResult result = vkCreateDevice(physicalDevice, &createInfo, nullptr, &device);

        if (result != VK_SUCCESS) {
            throw std::runtime_error("vkCreatDevice failed, code: " + std::to_string(static_cast<int>(result)));
        }

        vkGetDeviceQueue(device, *queueFamilies.graphics, 0, &graphicsQueue);
        vkGetDeviceQueue(device, *queueFamilies.present, 0, &presentQueue);

        std::cout << "Vulkan device OK\n";
    }

    void GpuContext::createSwapchain(SDL_Window* window) {
        VkSurfaceCapabilitiesKHR capabilities{};

        VkResult capsResult = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities);

        if (capsResult != VK_SUCCESS) {
            throw std::runtime_error("vkGetPhysicalDeviceSurfaceCapabilitiesKHR failed, code: " + std::to_string(static_cast<int>(capsResult)));
        }

        if (!(capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT)) {
            throw std::runtime_error("Swapchain images do not support TRANSFER_DST");
        }

        uint32_t formatCount = 0;

        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);

        if (formatCount == 0) {
            throw std::runtime_error("No surface formats");
        }

        std::vector<VkSurfaceFormatKHR> formats(formatCount);

        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data());

        VkSurfaceFormatKHR chosen = formats[0];

        for (const VkSurfaceFormatKHR format : formats) {
            if (format.format == VK_FORMAT_B8G8R8A8_UNORM && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                chosen = format;
                break;
            }
        }

        swapchainFormat = chosen.format;

        if (capabilities.currentExtent.width != UINT32_MAX) {
            swapchainExtent = capabilities.currentExtent;
        } else {
            int width = 0;
            int height = 0;

            SDL_Vulkan_GetDrawableSize(window, &width, &height);

            swapchainExtent.width = std::clamp(static_cast<uint32_t>(std::max(width, 1)), capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
            swapchainExtent.height = std::clamp(static_cast<uint32_t>(std::max(height, 1)), capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
        }

        uint32_t imageCount = capabilities.minImageCount + 1;
        
        if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount) {
            imageCount = capabilities.maxImageCount;
        }

        uint32_t familyIndices[] = {*queueFamilies.graphics, *queueFamilies.present};
        
        VkSwapchainCreateInfoKHR createInfo{};

        createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        createInfo.surface = surface;
        createInfo.minImageCount = imageCount;
        createInfo.imageFormat = chosen.format;
        createInfo.imageColorSpace = chosen.colorSpace;
        createInfo.imageExtent = swapchainExtent;
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

        if (*queueFamilies.graphics != *queueFamilies.present) {
            createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            createInfo.queueFamilyIndexCount = 2;
            createInfo.pQueueFamilyIndices = familyIndices;
        } else {
            createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        }

        createInfo.preTransform = capabilities.currentTransform;
        createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        createInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        createInfo.clipped = VK_TRUE;

        VkResult result = vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapchain);

        if (result != VK_SUCCESS) {
            throw std::runtime_error("vkCreateSwapchainKHR failed, code: " + std::to_string(static_cast<int>(result)));
        }

        uint32_t actualCount = 0;

        vkGetSwapchainImagesKHR(device, swapchain, &actualCount, nullptr);

        swapchainImages.resize(actualCount);

        vkGetSwapchainImagesKHR(device, swapchain, &actualCount, swapchainImages.data());

        std::cout << "Swapchain OK: " << swapchainExtent.width << "x" << swapchainExtent.height << ", images: " << actualCount << "\n";
    }

    void GpuContext::createCommandPool() {
        VkCommandPoolCreateInfo info{};

        info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        info.queueFamilyIndex = *queueFamilies.graphics;

        VkResult result = vkCreateCommandPool(device, &info, nullptr, &commandPool);

        if (result != VK_SUCCESS) {
            throw std::runtime_error("vkCreateCommandPool failed, code: " + std::to_string(static_cast<int>(result)));
        }
    }

    void GpuContext::createCommandBuffers() {
        commandBuffers.resize(swapchainImages.size());

        VkCommandBufferAllocateInfo info{};
        
        info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        info.commandPool = commandPool;
        info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        info.commandBufferCount = static_cast<uint32_t>(commandBuffers.size());

        if (vkAllocateCommandBuffers(device, &info, commandBuffers.data()) != VK_SUCCESS) {
            throw std::runtime_error("vkAllocateCommandBuffers failed");
        }
    }

    void GpuContext::createSyncObjects() {
        imageAvailable.resize(framesInFlight);
        renderFinished.resize(swapchainImages.size());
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

    void GpuContext::DrawFrame() {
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

        recordClear(commandBuffers[currentFrame], swapchainImages[imageIndex]);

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

        VkResult submitResult = vkQueueSubmit(graphicsQueue, 1, &submit, inFlight[currentFrame]);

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

        vkQueuePresentKHR(presentQueue, &present);

        currentFrame = (currentFrame + 1) % framesInFlight;

        framesRendered++;
    }

    void GpuContext::recordClear(VkCommandBuffer cmd, VkImage image) {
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

    void GpuContext::createQueryPool() {
        VkPhysicalDeviceProperties props{};

        vkGetPhysicalDeviceProperties(physicalDevice, &props);

        timestampPeriod = props.limits.timestampPeriod;

        uint32_t familyCount = 0;

        vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, nullptr);

        std::vector<VkQueueFamilyProperties> families(familyCount);

        vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, families.data());

        if (families[*queueFamilies.graphics].timestampValidBits == 0) {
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

    uint32_t GpuContext::findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags properties) const {
        VkPhysicalDeviceMemoryProperties memory{};

        vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memory);

        for (uint32_t i = 0; i < memory.memoryTypeCount; i++) {
            bool allowed = (typeBits & (1u << i)) != 0;
            bool matches = (memory.memoryTypes[i].propertyFlags & properties) == properties;

            if (allowed && matches) {
                return i;
            }
        }
        throw std::runtime_error("no suitable memory type");
    }

    GpuContext::RenderTarget GpuContext::createRenderTarget(uint32_t width, uint32_t height) {
        RenderTarget target;

        target.width = width;
        target.height = height;

        VkImageCreateInfo info{};

        info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = swapchainFormat;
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
        alloc.memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

        if (vkAllocateMemory(device, &alloc, nullptr, &target.memory) != VK_SUCCESS) {
            throw std::runtime_error("vkAllocateMemory failed");
        }

        vkBindImageMemory(device, target.image, target.memory, 0);

        return target;
    }

    void GpuContext::destroyRenderTarget(RenderTarget& target) {
        if (target.image != VK_NULL_HANDLE) {
            vkDestroyImage(device, target.image, nullptr);
        }

        if (target.memory != VK_NULL_HANDLE) {
            vkFreeMemory(device, target.memory, nullptr);
        }

        target = RenderTarget{};
    }
}