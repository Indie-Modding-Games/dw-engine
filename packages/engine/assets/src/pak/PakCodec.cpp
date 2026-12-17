#include "pak/PakCodec.hpp"

#include <AssetsPak.hpp>

#include <zstd.h>

#include <algorithm>
#include <format>
#include <memory>
#include <utility>

namespace dwe::assets::pak {

namespace {

struct FreeCompressor {
  void operator()(ZSTD_CCtx* context) const { ZSTD_freeCCtx(context); }
};

struct CodecFreeDecompressor {
  void operator()(ZSTD_DCtx* context) const { ZSTD_freeDCtx(context); }
};

// The first output buffer of a decompression, which then doubles as needed, so that what is
// allocated follows what the frame really expands to, not the size an archive claims.
constexpr std::size_t FirstOutputChunk = std::size_t{1} << 20U;

core::Result<void> setUp(ZSTD_CCtx* context) {
  for (const auto [parameter, value] :
       {std::pair{ZSTD_c_compressionLevel, PakZstdLevel}, std::pair{ZSTD_c_contentSizeFlag, 1},
        std::pair{ZSTD_c_checksumFlag, 0}, std::pair{ZSTD_c_dictIDFlag, 0},
        std::pair{ZSTD_c_nbWorkers, 0}}) {
    if (const std::size_t result = ZSTD_CCtx_setParameter(context, parameter, value);
        ZSTD_isError(result) != 0) {
      return core::fail(std::format("cannot set up zstd: {}", ZSTD_getErrorName(result)));
    }
  }
  return {};
}

// Grows the output when it is full, or tells why the frame cannot fit its size.
core::Result<void> makeRoom(std::vector<std::byte>& bytes, std::size_t produced, std::size_t total,
                            const ZSTD_inBuffer& input, std::size_t consumed) {
  if (produced < bytes.size()) {
    if (input.pos == input.size) {
      return core::fail("its zstd frame ends early");
    }
  } else if (bytes.size() < total) {
    bytes.resize(bytes.size() + std::min(total - bytes.size(), bytes.size()));
  } else if (input.pos == consumed) {
    // Full, and nothing more read: the frame holds more than its size.
    return core::fail("it decompresses to more than its size");
  }
  return {};
}

} // namespace

core::Result<std::optional<std::vector<std::byte>>> compress(std::span<const std::byte> bytes) {
  const std::unique_ptr<ZSTD_CCtx, FreeCompressor> context{ZSTD_createCCtx()};
  if (!context) {
    return core::fail("cannot create a zstd context");
  }
  if (auto ready = setUp(context.get()); !ready) {
    return std::unexpected{ready.error()};
  }
  std::vector<std::byte> compressed(ZSTD_compressBound(bytes.size()));
  const std::size_t size = ZSTD_compress2(context.get(), compressed.data(), compressed.size(),
                                          bytes.data(), bytes.size());
  if (ZSTD_isError(size) != 0) {
    return core::fail(std::format("zstd cannot compress: {}", ZSTD_getErrorName(size)));
  }
  if (size >= bytes.size()) {
    return std::nullopt;
  }
  compressed.resize(size);
  return std::optional{std::move(compressed)};
}

core::Result<std::vector<std::byte>> decompress(std::span<const std::byte> stored,
                                                std::uint64_t size) {
  if (ZSTD_getFrameContentSize(stored.data(), stored.size()) != size ||
      ZSTD_findFrameCompressedSize(stored.data(), stored.size()) != stored.size()) {
    return core::fail("it is not one zstd frame of its size");
  }
  const std::unique_ptr<ZSTD_DCtx, CodecFreeDecompressor> context{ZSTD_createDCtx()};
  if (!context) {
    return core::fail("cannot create a zstd context");
  }
  const auto total = static_cast<std::size_t>(size);
  std::vector<std::byte> bytes(std::min(total, FirstOutputChunk));
  ZSTD_inBuffer input{.src = stored.data(), .size = stored.size(), .pos = 0};
  std::size_t produced = 0;
  for (;;) {
    ZSTD_outBuffer output{.dst = bytes.data(), .size = bytes.size(), .pos = produced};
    const std::size_t consumed = input.pos;
    const std::size_t result = ZSTD_decompressStream(context.get(), &output, &input);
    if (ZSTD_isError(result) != 0) {
      return core::fail(std::format("zstd cannot decompress it: {}", ZSTD_getErrorName(result)));
    }
    produced = output.pos;
    if (result == 0) {
      break;
    }
    if (auto room = makeRoom(bytes, produced, total, input, consumed); !room) {
      return std::unexpected{room.error()};
    }
  }
  if (produced != total || input.pos != input.size) {
    return core::fail("it decompresses to the wrong size");
  }
  return bytes;
}

} // namespace dwe::assets::pak
