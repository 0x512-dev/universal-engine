#include "gpu/ShaderModule.h"

#include <stdexcept>

namespace ue {
    ShaderModule::ShaderModule(const GpuContext& gpu, const uint32_t* code, size_t sizeInBytes)
        : device(gpu.getDevice()) {
        VkShaderModuleCreateInfo info{};

        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize = sizeInBytes;
        info.pCode = code;

        if (vkCreateShaderModule(device, &info, nullptr, &module) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateShaderModule failed");
        }
    }

    ShaderModule::~ShaderModule() {
        vkDestroyShaderModule(device, module, nullptr);
    }
}
