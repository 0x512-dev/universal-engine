#pragma once

#include "gpu/GpuContext.h"

#include <cstddef>
#include <cstdint>

namespace ue {
    class ShaderModule {
        public:
            ShaderModule(const GpuContext& gpu, const uint32_t* code, size_t sizeInBytes);
            ~ShaderModule();

            ShaderModule(const ShaderModule&) = delete;
            ShaderModule& operator=(const ShaderModule&) = delete;

            VkShaderModule get() const { return module; }

        private:
            VkDevice device = VK_NULL_HANDLE;
            VkShaderModule module = VK_NULL_HANDLE;
    };
}
