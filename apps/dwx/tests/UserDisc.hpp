#pragma once

#include <DiscImage.hpp>
#include <DiscIso9660.hpp>
#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "disc_description.hpp"
#include "extractor.hpp"

namespace dwe::dwx::testing {

// The user's disc (DWE_DISC), opened and described for the extractors. Not movable: its Disc points
// into its image and volume.
class UserDisc {
public:
  // The opened disc, or nothing when DWE_DISC is not set: the running case is then skipped.
  static std::unique_ptr<UserDisc> open() {
    const std::optional<std::filesystem::path> path = test_support::userDisc();
    if (!path) {
      MESSAGE("DWE_DISC is not set: skipping the test on the user's disc");
      return nullptr;
    }
    auto image = formats::disc::DiscImage::open(*path);
    REQUIRE_MESSAGE(image.has_value(), (image ? std::string{} : image.error().message));
    auto volume = formats::disc::readIsoVolume(*image);
    REQUIRE_MESSAGE(volume.has_value(), (volume ? std::string{} : volume.error().message));
    return std::unique_ptr<UserDisc>{new UserDisc{std::move(*image), std::move(*volume)}};
  }
  UserDisc(const UserDisc&) = delete;
  UserDisc& operator=(const UserDisc&) = delete;
  UserDisc(UserDisc&&) = delete;
  UserDisc& operator=(UserDisc&&) = delete;
  ~UserDisc() = default;

  [[nodiscard]] const Disc& disc() const { return disc_; }
  [[nodiscard]] const formats::disc::IsoVolume& volume() const { return volume_; }
  [[nodiscard]] const DiscDescription& description() const { return description_; }

private:
  UserDisc(formats::disc::DiscImage image, formats::disc::IsoVolume volume)
      : image_{std::move(image)}, volume_{std::move(volume)},
        description_{describeDisc(image_, volume_)},
        disc_{image_, volume_, description_.info,
              description_.tables ? &*description_.tables : nullptr} {}

  formats::disc::DiscImage image_;
  formats::disc::IsoVolume volume_;
  DiscDescription description_;
  Disc disc_;
};

} // namespace dwe::dwx::testing
