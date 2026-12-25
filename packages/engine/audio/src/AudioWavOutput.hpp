#pragma once

#include <AudioOutput.hpp>
#include <CoreError.hpp>

#include <filesystem>
#include <memory>

namespace dwe::audio {

// An output without a device that writes the mix to a 16 bit WAV file, one second of sound per
// second of advance, to measure or keep what the game played. The file is whole after every second
// of it, so a run that ends badly keeps what it had. Fails when the file cannot be made.
[[nodiscard]] core::Result<std::unique_ptr<Output>>
openWavOutput(const std::filesystem::path& file);

} // namespace dwe::audio
