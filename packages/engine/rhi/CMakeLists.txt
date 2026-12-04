find_package(Vulkan REQUIRED)
find_package(vk-bootstrap CONFIG REQUIRED)
find_package(VulkanMemoryAllocator CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

dwe_add_module(rhi
    LAYER base
    SOURCES
        src/RhiBindless.cpp
        src/RhiBuffer.cpp
        src/CommandList.cpp
        src/RhiDevice.cpp
        src/FrameCapture.cpp
        src/RhiGpuDiagnosis.cpp
        src/RhiGpuReport.cpp
        src/RhiImage.cpp
        src/RhiPipeline.cpp
        src/swapchain/swapchain.cpp
        src/swapchain/swapchain_results.cpp
        src/SystemCheck.cpp
        src/system_facts.cpp
        src/RhiTexture.cpp
        src/UploadRing.cpp
        src/vma.cpp
        src/vulkan_calls.cpp
        src/VulkanPath.cpp
        src/VulkanCalls.cpp
    DEPS core platform
    PUBLIC_LIBS Vulkan::Vulkan
    PRIVATE_LIBS vk-bootstrap::vk-bootstrap GPUOpen::VulkanMemoryAllocator nlohmann_json::nlohmann_json)

if(WIN32)
    target_link_libraries(dwe_rhi PRIVATE user32 advapi32)
endif()
