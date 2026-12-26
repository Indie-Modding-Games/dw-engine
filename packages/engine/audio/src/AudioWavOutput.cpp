#include "AudioWavOutput.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <utility>

namespace dwe::audio {

namespace {

constexpr std::uint32_t HeaderBytes = 44;
constexpr std::uint32_t SampleBytes = 2;
constexpr auto Channels = static_cast<std::uint32_t>(OutputChannels);
constexpr float SampleTop = 32767.0F;

void put(std::ofstream& file, std::uint32_t value, std::size_t bytes) {
  for (std::size_t byte = 0; byte < bytes; ++byte) {
    file.put(static_cast<char>((value >> (8U * byte)) & 0xFFU));
  }
}

class WavOutput final : public NullOutput {
public:
  explicit WavOutput(std::ofstream file) : file_{std::move(file)} { writeHeader(); }
  ~WavOutput() override { writeHeader(); }
  WavOutput(const WavOutput&) = delete;
  WavOutput& operator=(const WavOutput&) = delete;
  WavOutput(WavOutput&&) = delete;
  WavOutput& operator=(WavOutput&&) = delete;

protected:
  void take(std::span<const float> frames) override {
    for (const float sample : frames) {
      const auto level =
          static_cast<std::int16_t>(std::lround(std::clamp(sample, -1.0F, 1.0F) * SampleTop));
      put(file_, static_cast<std::uint16_t>(level), SampleBytes);
    }
    dataBytes_ += static_cast<std::uint32_t>(frames.size()) * SampleBytes;
    if (dataBytes_ - writtenBytes_ >= MixSampleRate * Channels * SampleBytes) {
      writeHeader();
    }
  }

private:
  void writeHeader() {
    file_.seekp(0);
    file_.write("RIFF", 4);
    put(file_, HeaderBytes - 8 + dataBytes_, 4);
    file_.write("WAVEfmt ", 8);
    put(file_, 16, 4);
    put(file_, 1, 2);
    put(file_, Channels, 2);
    put(file_, MixSampleRate, 4);
    put(file_, MixSampleRate * Channels * SampleBytes, 4);
    put(file_, Channels * SampleBytes, 2);
    put(file_, SampleBytes * 8, 2);
    file_.write("data", 4);
    put(file_, dataBytes_, 4);
    file_.seekp(0, std::ios::end);
    file_.flush();
    writtenBytes_ = dataBytes_;
  }

  std::ofstream file_;
  std::uint32_t dataBytes_ = 0;
  std::uint32_t writtenBytes_ = 0;
};

} // namespace

core::Result<std::unique_ptr<Output>> openWavOutput(const std::filesystem::path& file) {
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  if (!stream) {
    return core::fail(std::format("cannot write the mix to {}", file.string()));
  }
  return std::make_unique<WavOutput>(std::move(stream));
}

} // namespace dwe::audio
