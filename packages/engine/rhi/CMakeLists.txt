find_package(Vulkan REQUIRED)
find_package(vk-bootstrap CONFIG REQUIRED)
find_package(VulkanMemoryAllocator CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

dwe_add_module(rhi
    LAYER base
    SOURCES
        src/RhiBindless.cpp
        src/RhiAllocatedBuffer.cpp
        src/RhiBuffer.cpp
        src/CommandList.cpp
        src/RhiDevice.cpp
        src/FrameCapture.cpp
        src/RhiGpuDiagnosis.cpp
        src/diagnosis/DeviceChoice.cpp
        src/diagnosis/DeviceRequirements.cpp
        src/diagnosis/DiagnosisJson.cpp
        src/diagnosis/DiagnosisText.cpp
        src/diagnosis/DriverVersions.cpp
        src/diagnosis/GpuFamilies.cpp
        src/diagnosis/ReasonBuilder.cpp
        src/RhiGpuReport.cpp
        src/RhiImage.cpp
        src/RhiPipeline.cpp
        src/swapchain/swapchain.cpp
        src/swapchain/swapchain_results.cpp
        src/swapchain/SwapchainImages.cpp
        src/SystemCheck.cpp
        src/system_facts.cpp
        src/RhiTexture.cpp
        src/UploadRing.cpp
        src/vma.cpp
        src/VulkanPath.cpp
        src/VulkanCalls.cpp
        src/ImageCommands.cpp
        src/bindless/BindlessDescriptors.cpp
        src/device/DeviceStart.cpp
        src/device/DeviceState.cpp
        src/device/FrameSlots.cpp
        src/device/HostImageCopies.cpp
        src/device/PipelineCache.cpp
        src/device/RetireQueue.cpp
        src/device/Sync2Calls.cpp
        src/device/ValidationLog.cpp
        src/device/VulkanSupportQuery.cpp
        src/device/WindowSurface.cpp
        src/device/WindowSwapchain.cpp
        src/report/GpuReportText.cpp
    DEPS core platform
    PUBLIC_LIBS Vulkan::Vulkan
    PRIVATE_LIBS vk-bootstrap::vk-bootstrap GPUOpen::VulkanMemoryAllocator nlohmann_json::nlohmann_json)

dwe_unity_exclude("defines VMA_IMPLEMENTATION, which must not reach the sources after it" src/vma.cpp)
if(WIN32)
    target_link_libraries(dwe_rhi PRIVATE user32 advapi32)
    dwe_unity_exclude("windows.h macros must not reach the sources after it" src/RhiGpuReport.cpp src/system_facts.cpp)
endif()
