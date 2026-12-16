#include <CesiumUtility/Hash.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

using namespace CesiumUtility;

// Hash::combine is constexpr.
static_assert(Hash::combine(1, 2) == Hash::combine(1, 2));

TEST_CASE("Hash::combine") {
  if constexpr (sizeof(size_t) == sizeof(uint64_t)) {
    // These are the values the out-of-line implementation produced, so moving
    // it into the header did not change any hash.
    CHECK(Hash::combine(0, 0) == size_t(0xa55db391e20904c2));
    CHECK(Hash::combine(1, 2) == size_t(0x7c42c69670f57a24));
    CHECK(Hash::combine(123456789, 987654321) == size_t(0x7ee274e4ecb7bf48));
  }

  CHECK(Hash::combine(1, 2) != Hash::combine(2, 2));
}
