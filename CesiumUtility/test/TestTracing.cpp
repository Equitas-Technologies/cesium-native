#include <CesiumUtility/Tracing.h>

#include <doctest/doctest.h>

// TrackSet only exists when tracing is enabled. Build with
// -DCESIUM_TRACING_ENABLED=ON to run these tests.
#if CESIUM_TRACING_ENABLED

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>

using namespace CesiumUtility::CesiumImpl;

namespace {

// Acquires a track and releases it again, as a TrackReference would, so that
// the track is no longer in use when its set is destroyed.
size_t acquireAndReleaseTrack(TrackSet& set) {
  size_t index = set.acquireTrack();
  set.addReference(index);
  set.releaseReference(index);
  return index;
}

size_t countOccurrences(const std::string& text, const std::string& pattern) {
  size_t count = 0;
  for (size_t pos = text.find(pattern); pos != std::string::npos;
       pos = text.find(pattern, pos + pattern.size())) {
    ++count;
  }
  return count;
}

} // namespace

TEST_CASE("TrackSet") {
  SUBCASE("move construction transfers the tracks") {
    TrackSet original("move construction");
    size_t index = acquireAndReleaseTrack(original);
    int64_t id = original.getTracingID(index);
    REQUIRE(id >= 0);

    TrackSet moved(std::move(original));

    CHECK(moved.getTracingID(index) == id);
    // NOLINTNEXTLINE(bugprone-use-after-move)
    CHECK(original.getTracingID(index) == -1);
  }

  SUBCASE("move assignment transfers the tracks") {
    TrackSet original("move assignment");
    size_t index = acquireAndReleaseTrack(original);
    int64_t id = original.getTracingID(index);
    REQUIRE(id >= 0);

    TrackSet moved("other");
    moved = std::move(original);

    CHECK(moved.getTracingID(index) == id);
    // NOLINTNEXTLINE(bugprone-use-after-move)
    CHECK(original.getTracingID(index) == -1);
  }

  SUBCASE("only the moved-to set ends a track's async event") {
    const std::filesystem::path directory(CESIUM_NATIVE_TEMP_DIR);
    std::filesystem::create_directories(directory);
    const std::filesystem::path tracePath = directory / "TrackSet-move.json";

    Tracer::instance().startTracing(tracePath.string());
    int64_t id = -1;
    {
      TrackSet original("moved track");
      size_t index = acquireAndReleaseTrack(original);
      id = original.getTracingID(index);
      TrackSet moved(std::move(original));
    }
    Tracer::instance().endTracing();

    std::ifstream file(tracePath);
    const std::string trace(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>());
    const std::string name =
        "\"name\":\"moved track " + std::to_string(id) + "\",";

    CHECK(countOccurrences(trace, name + "\"ph\":\"b\"") == 1);
    CHECK(countOccurrences(trace, name + "\"ph\":\"e\"") == 1);
  }
}

#endif // CESIUM_TRACING_ENABLED
