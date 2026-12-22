#include <DiscKnownReleases.hpp>

#include <array>
#include <string>

namespace dwe::formats::disc {

namespace {

// Only the retail releases are supported: US, EU and JP (original and revision 1). The executables'
// digests are the `sha1` of config/<version>/main.yaml in the decomp (dw_decomp), which checks its
// build against them. The digests of whole disc images (Redump's track hashes) are still missing:
// they must come from a verified dump or the Redump entry, never from a guess.
constexpr std::array KnownReleases = {
    KnownRelease{.sha1 = "31ec666b987d5b007dec40eecc4092d27ed9085b",
                 .version = "us",
                 .file = ReleaseFile::Executable,
                 .description = "US release, SLUS_010.32"},
    KnownRelease{.sha1 = "a805aad8bb6b2a12b145bd2172697aff7a28d25e",
                 .version = "eu",
                 .file = ReleaseFile::Executable,
                 .description = "EU release, SLES_029.14"},
    KnownRelease{.sha1 = "d11336b31aeceec48267062676e9c3f0833ec13f",
                 .version = "jp",
                 .file = ReleaseFile::Executable,
                 .description = "JP release, SLPS_017.97"},
    KnownRelease{.sha1 = "82212496037146885e96573bd43aa3f0f4ccee8e",
                 .version = "jp_rev1",
                 .file = ReleaseFile::Executable,
                 .description = "JP release, revision 1, SLPS_017.97"},
    // The card game: the `sha1` of config/<version>/main.yaml in its decomp.
    KnownRelease{.sha1 = "fa4e03b5e0671dce399a35f2747080ced492d2c3",
                 .version = "us",
                 .file = ReleaseFile::Executable,
                 .description = "card game, US release, SLUS_013.28",
                 .game = ReleaseGame::Duel},
    KnownRelease{.sha1 = "050ae623135d5c233c255c9e76956eaeabd2fa6e",
                 .version = "eu",
                 .file = ReleaseFile::Executable,
                 .description = "card game, EU release, SLES_039.00",
                 .game = ReleaseGame::Duel},
    KnownRelease{.sha1 = "447c5256757685728bfbecaf3b3b2e7c0164b6cc",
                 .version = "jp",
                 .file = ReleaseFile::Executable,
                 .description = "card game, JP release, SLPS_025.06",
                 .game = ReleaseGame::Duel},
};

} // namespace

std::span<const KnownRelease> knownReleases() {
  return KnownReleases;
}

std::optional<KnownRelease> findKnownRelease(const core::Sha1Digest& digest) {
  const std::string hex = core::toHex(digest);
  for (const auto& release : KnownReleases) {
    if (release.sha1 == hex) {
      return release;
    }
  }
  return std::nullopt;
}

std::string_view releaseFileName(ReleaseFile file) {
  switch (file) {
  case ReleaseFile::DiscImage:
    return "disc image";
  case ReleaseFile::Executable:
    return "executable";
  }
  return "unknown";
}

std::string_view releaseGameName(ReleaseGame game) {
  switch (game) {
  case ReleaseGame::Base:
    return "base";
  case ReleaseGame::Duel:
    return "duel";
  }
  return "base";
}

} // namespace dwe::formats::disc
