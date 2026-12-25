# rhi

The only module that talks to the graphics API: the device, buffers, images, textures, pipelines and the bindless
table, plus the GPU report and diagnosis. Its `shaders/` hold the shader modules that all the others import
(`import dwe.bindless;`). Documentation: [modules/engine/rhi](https://indie-modding-games.github.io/dw-engine/modules/engine/rhi).

## Public files

- `CommandList.hpp`: records render passes and draws into a frame's command buffer
- `FrameCapture.hpp`: copies the presented frame back as RGBA pixels
- `LinearAllocator.hpp`: aligned ranges of a fixed capacity, handed out until reset
- `RequiredFeatures.hpp`: the device features every path needs
- `RhiAllocatedBuffer.hpp`: a buffer and its memory, freed once the GPU is done with them
- `RhiBindless.hpp`: the bindless texture table, its samplers and its pipeline layout
- `RhiBuffer.hpp`: buffers in GPU memory and what they are used for
- `RhiDevice.hpp`: the Vulkan device, its frames and swapchain, and its start options
- `RhiGpuDiagnosis.hpp`: why a computer cannot run the game on its GPU, and the facts behind it
- `RhiGpuReport.hpp`: the process-wide record of the GPU and its last calls, for crash and device-lost reports
- `RhiImage.hpp`: 2D images, render targets and their views
- `RhiImageCommands.hpp`: barriers, layout changes, clears and copies of images in a command buffer
- `RhiPipeline.hpp`: graphics pipelines and their vertex layouts
- `RhiStartFailure.hpp`: where the device start failed, carried by `Device::create`'s error
- `RhiTexture.hpp`: sampled textures, compressed or not, with their mip levels
- `RhiTypes.hpp`: pixel formats, extents and the other plain types every part shares
- `RhiValidationLog.hpp`: what the validation layer reported to a device
- `SlotAllocator.hpp`: reusable indices, used for the bindless slots
- `SystemCheck.hpp`: the check of the computer before the game starts
- `UploadRing.hpp`: the per-frame ring the CPU writes and the GPU reads
- `VulkanCalls.hpp`: shared Vulkan helpers: formats, transitions, copies and one-off submits
- `VulkanPath.hpp`: which Vulkan path (1.4, 1.3 or the 1.2 compatible mode) a GPU takes

## Diagram

```mermaid
graph LR
  Device --> DeviceState
  DeviceState --> GpuContext
  DeviceState --> FrameSlots
  DeviceState --> WindowSwapchain --> Swapchain
  DeviceState --> PipelineCache
  DeviceState --> HostImageCopies
  Buffer & Image & Texture & GraphicsPipeline --> Device
  BindlessTable --> BindlessDescriptors
  CommandList -.extends.-> ImageCommands
  GpuDiagnosis --> SystemFacts
```

## Build

```sh
packages/tooling/dev.sh build --filter rhi
packages/tooling/dev.sh test --filter rhi       # its tests (ctest label rhi)
packages/tooling/dev.sh test --filter ...rhi    # and those of everything that depends on it
```
