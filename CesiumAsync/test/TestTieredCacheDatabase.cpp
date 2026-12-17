#include <CesiumAsync/CacheItem.h>
#include <CesiumAsync/HttpHeaders.h>
#include <CesiumAsync/TieredCacheDatabase.h>

#include <doctest/doctest.h>
#include <spdlog/logger.h>
#include <spdlog/sinks/null_sink.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace CesiumAsync;

namespace {

std::shared_ptr<spdlog::logger> quietLogger() {
  return std::make_shared<spdlog::logger>(
      "test",
      std::make_shared<spdlog::sinks::null_sink_mt>());
}

// A new, empty directory, removed when this goes out of scope.
class TemporaryDirectory {
public:
  TemporaryDirectory() {
    std::random_device random;
    _path = std::filesystem::temp_directory_path() /
            ("tiered-cache-test-" + std::to_string(random()) + "-" +
             std::to_string(random()));
    std::filesystem::create_directories(_path);
  }
  ~TemporaryDirectory() {
    std::error_code ec;
    std::filesystem::remove_all(_path, ec);
  }
  TemporaryDirectory(const TemporaryDirectory&) = delete;
  TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

  const std::filesystem::path& path() const { return _path; }
  std::string string() const {
    const std::u8string utf8 = _path.u8string();
    return std::string(utf8.begin(), utf8.end());
  }

private:
  std::filesystem::path _path;
};

TieredCacheDatabase::Options options(
    uint64_t memoryBytes,
    uint64_t diskBytes,
    const std::string& directory,
    size_t spillBatch = 64,
    bool persistent = false) {
  TieredCacheDatabase::Options result;
  result.memoryBytes = memoryBytes;
  result.diskBytes = diskBytes;
  result.directory = directory;
  result.spillBatch = spillBatch;
  result.persistent = persistent;
  return result;
}

std::vector<std::byte> payload(size_t size, uint8_t seed) {
  std::vector<std::byte> data(size);
  for (size_t i = 0; i < size; ++i)
    data[i] = std::byte(uint8_t(seed + i * 31));
  return data;
}

void store(
    TieredCacheDatabase& cache,
    const std::string& key,
    const std::vector<std::byte>& data,
    uint16_t status = 200) {
  const HttpHeaders requestHeaders{{"Accept", "*/*"}};
  const HttpHeaders responseHeaders{
      {"Content-Type", "application/octet-stream"},
      {"Cache-Control", "max-age=3600"}};
  CHECK(cache.storeEntry(
      key,
      1234567890,
      "https://example.test/" + key,
      "GET",
      requestHeaders,
      status,
      responseHeaders,
      std::span<const std::byte>(data)));
}

bool holds(
    const TieredCacheDatabase& cache,
    const std::string& key,
    const std::vector<std::byte>& data) {
  const std::optional<CacheItem> item = cache.getEntry(key);
  return item && item->cacheResponse.data == data;
}

size_t filesIn(const std::filesystem::path& directory) {
  size_t count = 0;
  for ([[maybe_unused]] const auto& entry :
       std::filesystem::directory_iterator(directory))
    ++count;
  return count;
}

const std::filesystem::path persistentFile = "cesium-request-cache.mdb";

} // namespace

TEST_CASE("TieredCacheDatabase") {
  SUBCASE("round-trips a response") {
    TemporaryDirectory directory;
    TieredCacheDatabase cache(
        quietLogger(),
        options(1 << 20, 4 << 20, directory.string()));
    const std::vector<std::byte> data = payload(1000, 1);
    store(cache, "a", data, 203);

    const std::optional<CacheItem> item = cache.getEntry("a");
    REQUIRE(item.has_value());
    CHECK(item->expiryTime == 1234567890);
    CHECK(item->cacheRequest.method == "GET");
    CHECK(item->cacheRequest.url == "https://example.test/a");
    CHECK(item->cacheRequest.headers.at("accept") == "*/*");
    CHECK(item->cacheResponse.statusCode == 203);
    CHECK(
        item->cacheResponse.headers.at("content-type") ==
        "application/octet-stream");
    CHECK(item->cacheResponse.data == data);
    CHECK(!cache.getEntry("missing").has_value());

    // Storing again replaces the response.
    const std::vector<std::byte> replacement = payload(10, 9);
    store(cache, "a", replacement);
    CHECK(holds(cache, "a", replacement));
    CHECK(cache.prune());
    CHECK(!cache.isPersistent());

#ifndef _WIN32
    // The temporary LMDB file is unlinked once it is open.
    if (cache.hasDiskTier())
      CHECK(filesIn(directory.path()) == 0);
#endif
  }

  SUBCASE("spills evicted responses to disk") {
    TemporaryDirectory directory;
    TieredCacheDatabase cache(
        quietLogger(),
        options(64 << 10, 16 << 20, directory.string(), 4));
    if (!cache.hasDiskTier())
      return;

    std::vector<std::vector<std::byte>> responses;
    for (int i = 0; i < 100; ++i) {
      responses.push_back(payload(size_t(4000 + i), uint8_t(i)));
      store(cache, "tile-" + std::to_string(i), responses.back());
    }
    cache.flush();

    TieredCacheDatabase::Statistics stats = cache.statistics();
    CHECK(stats.memoryBytesUsed <= 64 << 10);
    CHECK(stats.memoryEntries > 0);
    CHECK(stats.diskWrites > 0);
    CHECK(stats.pendingEntries == 0);
    // Every response is still readable, from one tier or the other.
    for (int i = 0; i < 100; ++i)
      CHECK(holds(cache, "tile-" + std::to_string(i), responses[size_t(i)]));
    stats = cache.statistics();
    CHECK(stats.diskHits > 0);
    CHECK(stats.misses == 0);

    // A response read back from LMDB is not written again when evicted.
    const uint64_t writes = stats.diskWrites;
    for (int round = 0; round < 3; ++round)
      for (int i = 0; i < 100; ++i)
        cache.getEntry("tile-" + std::to_string(i));
    cache.flush();
    CHECK(cache.statistics().diskWrites == writes);

    CHECK(cache.clearAll());
    CHECK(!cache.getEntry("tile-0").has_value());
    stats = cache.statistics();
    CHECK(stats.memoryEntries == 0);
    CHECK(stats.diskEntries == 0);
  }

  SUBCASE("answers lookups from responses waiting to be written") {
    TemporaryDirectory directory;
    // A batch larger than anything stored keeps evictions waiting.
    TieredCacheDatabase cache(
        quietLogger(),
        options(16 << 10, 16 << 20, directory.string(), 1000));
    if (!cache.hasDiskTier())
      return;

    for (int i = 0; i < 20; ++i)
      store(cache, "s" + std::to_string(i), payload(3000, uint8_t(i)));
    CHECK(cache.statistics().pendingEntries > 0);
    for (int i = 0; i < 20; ++i)
      CHECK(holds(cache, "s" + std::to_string(i), payload(3000, uint8_t(i))));
    const TieredCacheDatabase::Statistics stats = cache.statistics();
    CHECK(stats.spillHits > 0);
    CHECK(stats.misses == 0);
  }

  SUBCASE("evicts the oldest responses from disk first") {
    TemporaryDirectory directory;
    TieredCacheDatabase cache(
        quietLogger(),
        options(32 << 10, 256 << 10, directory.string(), 8));
    if (!cache.hasDiskTier())
      return;

    for (int i = 0; i < 200; ++i)
      store(cache, "t" + std::to_string(i), payload(8000, uint8_t(i)));
    cache.flush();
    const TieredCacheDatabase::Statistics stats = cache.statistics();
    CHECK(stats.diskBytesUsed <= 256 << 10);
    CHECK(stats.diskEvictions > 0);
    CHECK(stats.diskErrors == 0);
    CHECK(!cache.getEntry("t0").has_value());
    CHECK(holds(cache, "t199", payload(8000, uint8_t(199))));
  }

  SUBCASE("does not serve a replaced response from disk") {
    TemporaryDirectory directory;
    TieredCacheDatabase cache(
        quietLogger(),
        options(8 << 10, 64 << 10, directory.string(), 1));
    if (!cache.hasDiskTier())
      return;

    // Evict "aa" to disk. Keys and responses of equal size rank equally, so
    // each new response displaces the oldest.
    store(cache, "aa", payload(4000, 1));
    for (int i = 0; i < 4; ++i)
      store(cache, "f" + std::to_string(i), payload(4000, uint8_t(i)));
    cache.flush();
    REQUIRE(holds(cache, "aa", payload(4000, 1)));
    REQUIRE(cache.statistics().diskHits == 1);

    // The replacement fits neither tier, so neither keeps "aa".
    store(cache, "aa", payload(40000, 2));
    cache.flush();
    CHECK(!cache.getEntry("aa").has_value());
  }

  SUBCASE("keeps small popular responses in memory ahead of large ones") {
    TieredCacheDatabase cache(quietLogger(), options(100 << 10, 0, ""));
    for (int i = 0; i < 20; ++i)
      store(cache, "small-" + std::to_string(i), payload(1000, uint8_t(i)));
    for (int round = 0; round < 5; ++round)
      for (int i = 0; i < 20; ++i)
        cache.getEntry("small-" + std::to_string(i));
    for (int i = 0; i < 10; ++i)
      store(cache, "large-" + std::to_string(i), payload(30000, uint8_t(i)));
    for (int i = 0; i < 20; ++i)
      CHECK(cache.getEntry("small-" + std::to_string(i)).has_value());
    CHECK(!cache.hasDiskTier());
    CHECK(cache.statistics().memoryBytesUsed <= 100 << 10);
  }

  SUBCASE("without a disk tier, drops a response too large for memory") {
    TieredCacheDatabase cache(quietLogger(), options(10 << 10, 0, ""));
    store(cache, "big", payload(20000, 1));
    CHECK(!cache.getEntry("big").has_value());
    CHECK(cache.statistics().memoryBytesUsed == 0);
  }

  SUBCASE("removes temporary files that earlier processes left") {
    TemporaryDirectory directory;
    std::ofstream(directory.path() / "cesium-request-cache-1-2.mdb") << "old";
    std::ofstream(directory.path() / "unrelated.txt") << "keep";
    std::ofstream(directory.path() / persistentFile) << "keep";
    {
      TieredCacheDatabase cache(
          quietLogger(),
          options(1 << 20, 1 << 20, directory.string()));
      if (!cache.hasDiskTier())
        return;
    }
    CHECK(!std::filesystem::exists(
        directory.path() / "cesium-request-cache-1-2.mdb"));
    CHECK(std::filesystem::exists(directory.path() / "unrelated.txt"));
    CHECK(std::filesystem::exists(directory.path() / persistentFile));
    CHECK(filesIn(directory.path()) == 2);
  }
}

TEST_CASE("TieredCacheDatabase persistence") {
  TemporaryDirectory directory;
  const auto persistentOptions = [&](uint64_t diskBytes = 4 << 20) {
    return options(64 << 10, diskBytes, directory.string(), 8, true);
  };

  {
    TieredCacheDatabase cache(quietLogger(), persistentOptions());
    if (!cache.hasDiskTier())
      return;
    CHECK(cache.isPersistent());
    for (int i = 0; i < 20; ++i)
      store(cache, "p" + std::to_string(i), payload(1000, uint8_t(i)));
  }
  REQUIRE(std::filesystem::exists(directory.path() / persistentFile));

  SUBCASE("reopens the responses a previous cache stored") {
    TieredCacheDatabase cache(quietLogger(), persistentOptions());
    CHECK(cache.isPersistent());
    CHECK(cache.statistics().diskEntries == 20);
    for (int i = 0; i < 20; ++i)
      CHECK(holds(cache, "p" + std::to_string(i), payload(1000, uint8_t(i))));
    CHECK(cache.statistics().diskHits == 20);
  }

  SUBCASE("keeps first-in, first-out order across processes") {
    // Each response takes about 1.1 KB on disk, so this keeps about 4.
    {
      TieredCacheDatabase cache(quietLogger(), persistentOptions(4500));
      CHECK(cache.statistics().diskBytesUsed <= 4500);
      CHECK(!cache.getEntry("p0").has_value());
      CHECK(holds(cache, "p19", payload(1000, 19)));
      store(cache, "newest", payload(1000, 99));
    }
    TieredCacheDatabase cache(quietLogger(), persistentOptions(4500));
    CHECK(holds(cache, "newest", payload(1000, 99)));
    CHECK(!cache.getEntry("p15").has_value());
  }

  SUBCASE("is used by one cache at a time") {
    TieredCacheDatabase first(quietLogger(), persistentOptions());
    TieredCacheDatabase second(quietLogger(), persistentOptions());
    CHECK(first.isPersistent());
    CHECK(!second.isPersistent());
    CHECK(second.hasDiskTier());
    CHECK(second.statistics().diskEntries == 0);
  }

  SUBCASE("is not opened by a temporary cache") {
    {
      TieredCacheDatabase cache(
          quietLogger(),
          options(64 << 10, 4 << 20, directory.string()));
      CHECK(!cache.isPersistent());
      CHECK(!cache.getEntry("p0").has_value());
    }
    TieredCacheDatabase cache(quietLogger(), persistentOptions());
    CHECK(cache.statistics().diskEntries == 20);
  }

  SUBCASE("stays empty after being cleared") {
    {
      TieredCacheDatabase cache(quietLogger(), persistentOptions());
      CHECK(cache.clearAll());
    }
    TieredCacheDatabase cache(quietLogger(), persistentOptions());
    CHECK(cache.isPersistent());
    CHECK(cache.statistics().diskEntries == 0);
    store(cache, "after", payload(100, 1));
    CHECK(holds(cache, "after", payload(100, 1)));
  }

  SUBCASE("recreates a file it cannot open") {
    std::filesystem::remove(directory.path() / persistentFile);
    std::ofstream(directory.path() / persistentFile, std::ios::binary)
        << std::string(8192, 'x');
    {
      TieredCacheDatabase cache(quietLogger(), persistentOptions());
      CHECK(cache.isPersistent());
      CHECK(cache.statistics().diskEntries == 0);
      store(cache, "fresh", payload(500, 3));
    }
    TieredCacheDatabase cache(quietLogger(), persistentOptions());
    CHECK(holds(cache, "fresh", payload(500, 3)));
  }
}
