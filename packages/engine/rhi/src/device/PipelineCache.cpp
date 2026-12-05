#include "device/PipelineCache.hpp"

#include <CoreLog.hpp>
#include <RhiGpuReport.hpp>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace dwe::rhi {
namespace {

std::vector<char> readFile(const std::filesystem::path& file) {
  std::vector<char> data;
  if (!file.empty()) {
    std::ifstream stream{file, std::ios::binary};
    data.assign(std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{});
  }
  return data;
}

bool writtenByThisGpu(VkPhysicalDevice physicalDevice, const std::vector<char>& data) {
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(physicalDevice, &properties);
  VkPipelineCacheHeaderVersionOne header{};
  if (data.size() <= sizeof(header)) {
    return false;
  }
  std::memcpy(&header, data.data(), sizeof(header));
  return header.headerSize >= sizeof(header) &&
         header.headerVersion == VK_PIPELINE_CACHE_HEADER_VERSION_ONE &&
         header.vendorID == properties.vendorID && header.deviceID == properties.deviceID &&
         std::ranges::equal(header.pipelineCacheUUID, properties.pipelineCacheUUID);
}

bool writeFile(const std::filesystem::path& file, const std::vector<char>& data) {
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  std::filesystem::path partial = file;
  partial += ".partial";
  {
    std::ofstream stream{partial, std::ios::binary | std::ios::trunc};
    stream.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!stream) {
      return false;
    }
  }
  std::filesystem::rename(partial, file, error);
  return !error;
}

} // namespace

void PipelineCache::create(VkPhysicalDevice physicalDevice, VkDevice device,
                           std::filesystem::path file) {
  device_ = device;
  file_ = std::move(file);
  std::vector<char> data = readFile(file_);
  if (!data.empty() && !writtenByThisGpu(physicalDevice, data)) {
    core::logInfo("pipeline cache: {} is from another GPU or driver; starting a new one",
                  file_.string());
    data.clear();
  }
  const VkPipelineCacheCreateInfo info{.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
                                       .pNext = nullptr,
                                       .flags = 0,
                                       .initialDataSize = data.size(),
                                       .pInitialData = data.empty() ? nullptr : data.data()};
  if (vkCreatePipelineCache(device_, &info, nullptr, &cache_) != VK_SUCCESS) {
    cache_ = VK_NULL_HANDLE;
    return;
  }
  savedBytes_ = data.size();
  if (!data.empty()) {
    core::logInfo("pipeline cache: {} KiB from {}", data.size() / 1024, file_.string());
  }
}

void PipelineCache::save() {
  if (cache_ == VK_NULL_HANDLE || file_.empty() || gpuDeviceLost()) {
    return;
  }
  std::size_t size = 0;
  if (vkGetPipelineCacheData(device_, cache_, &size, nullptr) != VK_SUCCESS ||
      size <= savedBytes_) {
    return;
  }
  std::vector<char> data(size);
  if (vkGetPipelineCacheData(device_, cache_, &size, data.data()) != VK_SUCCESS) {
    return;
  }
  data.resize(size);
  if (writeFile(file_, data)) {
    savedBytes_ = size;
  }
}

void PipelineCache::destroy() {
  if (cache_ != VK_NULL_HANDLE) {
    vkDestroyPipelineCache(device_, cache_, nullptr);
    cache_ = VK_NULL_HANDLE;
  }
}

} // namespace dwe::rhi
