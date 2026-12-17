#pragma once

#include <doctest/doctest.h>
#include <ktx.h>

#include <cstddef>
#include <cstdlib>
#include <vector>

namespace dwe::test_support {

// The bytes of a KTX2 file libktx writes from this texture, which it then destroys.
inline std::vector<std::byte> ktx2FileOf(ktxTexture2* texture) {
  ktx_uint8_t* written = nullptr;
  ktx_size_t size = 0;
  const KTX_error_code result = ktxTexture2_WriteToMemory(texture, &written, &size);
  ktxTexture2_Destroy(texture);
  REQUIRE(result == KTX_SUCCESS);
  const auto* begin = reinterpret_cast<const std::byte*>(written);
  std::vector<std::byte> bytes{begin, begin + size};
  // NOLINTNEXTLINE(cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory): libktx allocates it with malloc
  std::free(written);
  return bytes;
}

} // namespace dwe::test_support
