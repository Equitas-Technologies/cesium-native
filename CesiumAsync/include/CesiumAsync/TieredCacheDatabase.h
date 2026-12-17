#pragma once

#include <CesiumAsync/ICacheDatabase.h>
#include <CesiumAsync/Library.h>

#include <spdlog/fwd.h>

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace CesiumAsync {

/**
 * @brief A request cache with a memory tier evicted by GDSF, backed by an LMDB
 * file evicted first in, first out.
 *
 * The memory tier ranks each response by how often it is read divided by its
 * size, so many small, reused tiles stay in memory ahead of a few large ones.
 * Responses it evicts wait in a spill buffer while a background thread writes
 * them to LMDB in batches. A hit in LMDB or in the spill buffer copies the
 * response back into memory.
 *
 * By default the cache lasts only as long as the process. The LMDB file is
 * opened with no locking and no syncing. On POSIX systems it is unlinked as
 * soon as it is open, so the operating system removes it when the process
 * ends, even after a crash. Elsewhere it is deleted when the cache is
 * destroyed, and files that earlier processes left are deleted at startup.
 *
 * With @ref Options::persistent set, the LMDB file is kept and reopened by
 * the next process instead, as a cache like @ref SqliteCache would be.
 *
 * Set @ref Options::diskBytes to zero, or build cesium-native with
 * `CESIUM_DISABLE_LMDB`, to use the memory tier alone. LMDB is not available
 * in WebAssembly or Universal Windows Platform builds. Every method is
 * thread-safe.
 */
class CESIUMASYNC_API TieredCacheDatabase : public ICacheDatabase {
public:
  /**
   * @brief Options for a @ref TieredCacheDatabase, fixed when it is
   * constructed.
   */
  struct Options {
    /** @brief Memory tier budget in bytes, including bookkeeping. */
    uint64_t memoryBytes = 128ull << 20;

    /** @brief LMDB tier budget in bytes. Zero disables the disk tier. */
    uint64_t diskBytes = 1ull << 30;

    /**
     * @brief The directory for the LMDB file, as UTF-8. It is created if it
     * does not exist. If empty, the disk tier is disabled.
     */
    std::string directory;

    /** @brief Most entries written to LMDB in one transaction. */
    size_t spillBatch = 64;

    /**
     * @brief Most bytes waiting to be written to LMDB. When the writer falls
     * this far behind, the oldest waiting responses are dropped instead.
     */
    uint64_t maxPendingBytes = 64ull << 20;

    /**
     * @brief Whether the disk tier outlives the process.
     *
     * When true, responses are kept in `cesium-request-cache.mdb` in
     * @ref Options::directory, and the next cache constructed with the same
     * directory reopens them. Every response is written to the disk tier as
     * well as the memory tier, and the destructor waits until the writes have
     * finished. Only one process can use the file at a time. If another
     * process holds it, this cache uses a temporary file instead, as it does
     * when this option is false.
     *
     * Some content may not be stored beyond the session that requested it.
     * For example, Google's Map Tiles API policies forbid keeping
     * Photorealistic 3D Tiles longer than that. Leave this false when loading
     * such content.
     */
    bool persistent = false;
  };

  /** @brief Counters and sizes since construction. */
  struct Statistics {
    /** @brief Lookups answered from the memory tier. */
    uint64_t memoryHits = 0;
    /** @brief Lookups answered from responses waiting to be written. */
    uint64_t spillHits = 0;
    /** @brief Lookups answered from the LMDB tier. */
    uint64_t diskHits = 0;
    /** @brief Lookups that found nothing. */
    uint64_t misses = 0;
    /** @brief Calls to @ref TieredCacheDatabase::storeEntry. */
    uint64_t stores = 0;
    /** @brief Responses the memory tier evicted. */
    uint64_t memoryEvictions = 0;
    /** @brief Responses dropped because the writer fell behind. */
    uint64_t spillDrops = 0;
    /** @brief Responses written to LMDB. */
    uint64_t diskWrites = 0;
    /** @brief Bytes written to LMDB. */
    uint64_t diskWriteBytes = 0;
    /** @brief Responses the LMDB tier evicted. */
    uint64_t diskEvictions = 0;
    /** @brief LMDB operations that failed. */
    uint64_t diskErrors = 0;
    /** @brief Bytes the memory tier holds, including bookkeeping. */
    uint64_t memoryBytesUsed = 0;
    /** @brief Bytes waiting to be written to LMDB. */
    uint64_t pendingBytes = 0;
    /** @brief Bytes the LMDB tier holds, including keys. */
    uint64_t diskBytesUsed = 0;
    /** @brief Responses in the memory tier. */
    size_t memoryEntries = 0;
    /** @brief Responses waiting to be written to LMDB. */
    size_t pendingEntries = 0;
    /** @brief Responses in the LMDB tier. */
    size_t diskEntries = 0;
  };

  /**
   * @brief Constructs a cache, opening its LMDB file if it has a disk tier.
   *
   * If the LMDB file cannot be opened, the cache logs a warning and uses the
   * memory tier alone.
   *
   * @param pLogger The logger that receives warnings. If null, the spdlog
   * default logger is used.
   * @param options The cache's options.
   */
  TieredCacheDatabase(
      const std::shared_ptr<spdlog::logger>& pLogger,
      const Options& options);

  /**
   * @brief Stops the background writer and closes the LMDB file.
   *
   * A temporary LMDB file is deleted. With @ref Options::persistent, this
   * first waits until every waiting response has been written.
   */
  ~TieredCacheDatabase() noexcept override;

  TieredCacheDatabase(const TieredCacheDatabase&) = delete;
  TieredCacheDatabase& operator=(const TieredCacheDatabase&) = delete;

  /** @copydoc ICacheDatabase::getEntry */
  std::optional<CacheItem> getEntry(const std::string& key) const override;

  /** @copydoc ICacheDatabase::storeEntry */
  bool storeEntry(
      const std::string& key,
      std::time_t expiryTime,
      const std::string& url,
      const std::string& requestMethod,
      const HttpHeaders& requestHeaders,
      uint16_t statusCode,
      const HttpHeaders& responseHeaders,
      const std::span<const std::byte>& responseData) override;

  /**
   * @brief Does nothing, because both tiers evict as they fill.
   *
   * @return Always true.
   */
  bool prune() override;

  /** @copydoc ICacheDatabase::clearAll */
  bool clearAll() override;

  /** @brief Whether the LMDB tier is open. */
  bool hasDiskTier() const noexcept;

  /**
   * @brief Whether the LMDB tier is open and outlives the process.
   *
   * This is false if @ref Options::persistent was not set, or if another
   * process held the persistent file.
   */
  bool isPersistent() const noexcept;

  /** @brief Gets the counters and sizes since construction. */
  Statistics statistics() const;

  /** @brief Logs how lookups were served, if there were any. */
  void logStatistics() const;

  /** @brief Blocks until every response waiting to be written is written. */
  void flush() const;

private:
  using Blob = std::shared_ptr<const std::vector<std::byte>>;

  struct MemoryEntry {
    Blob blob;
    uint64_t bytes;
    uint64_t frequency;
    double priority;
    uint64_t tick;
    // Whether LMDB may lack this response, so eviction must write it.
    bool dirty;
  };

  // A null blob removes the key from LMDB instead of writing it.
  struct PendingWrite {
    Blob blob;
    bool dirty;
  };

  struct DiskEntry {
    uint64_t sequence;
    uint64_t bytes;
  };

  struct Disk;

  void openDisk();
  void loadDiskIndex();

  // Memory tier and spill buffer. The caller holds _memoryMutex.
  // Returns false when GDSF declines to admit the response.
  bool insertLocked(const std::string& key, Blob blob, bool dirty) const;
  bool canAdmitLocked(uint64_t bytes) const;
  void touchLocked(const std::string& key, MemoryEntry& entry) const;
  void eraseLocked(const std::string& key) const;
  void spillLocked(const std::string& key, Blob blob, bool dirty) const;
  void erasePendingLocked(const std::string& key) const;

  // Disk tier. These take _diskMutex.
  Blob readDisk(const std::string& key) const;
  void writeDisk(
      const std::vector<std::pair<std::string, PendingWrite>>& batch,
      uint64_t epoch) const;
  void evictDiskLocked(void* pTxn, uint64_t bytesNeeded) const;
  void resetDiskLocked(const char* reason, int rc) const;
  bool emptyDiskLocked() const;

  void writerLoop();
  // Writes every queued response to the disk tier. Called by the writer
  // thread with _memoryMutex held through `lock`, which it releases while
  // writing to disk.
  void spillPendingLocked(
      std::unique_lock<std::mutex>& lock,
      std::vector<std::pair<std::string, PendingWrite>>& batch);

  std::shared_ptr<spdlog::logger> _pLogger;
  Options _options;

  mutable std::mutex _memoryMutex;
  mutable std::condition_variable _spillQueued;
  mutable std::condition_variable _spillWritten;
  mutable std::unordered_map<std::string, MemoryEntry> _memory;
  // Lowest priority first; ties go to the entry touched longest ago.
  mutable std::set<std::tuple<double, uint64_t, std::string>> _byPriority;
  mutable uint64_t _tick = 0;
  mutable std::unordered_map<std::string, PendingWrite> _pending;
  mutable std::deque<std::string> _pendingOrder;
  mutable uint64_t _pendingBytes = 0;
  mutable size_t _writesInFlight = 0;
  mutable size_t _flushesWaiting = 0;
  mutable double _inflation = 0.0;
  mutable uint64_t _memoryBytesUsed = 0;
  mutable Statistics _stats;
  bool _stopping = false;

  // Changed with both mutexes held, so either one guards a read.
  mutable uint64_t _epoch = 0;

  mutable std::mutex _diskMutex;
  std::unique_ptr<Disk> _pDisk;
  mutable std::unordered_map<std::string, DiskEntry> _diskIndex;
  mutable std::map<uint64_t, std::string> _diskFifo;
  // Unused without LMDB.
  [[maybe_unused]] mutable uint64_t _nextSequence = 1;
  mutable uint64_t _diskBytesUsed = 0;
  // Starts at Options::diskBytes, lowered if LMDB's map fills first.
  mutable uint64_t _diskBudget = 0;
  mutable uint64_t _diskWrites = 0;
  mutable uint64_t _diskWriteBytes = 0;
  mutable uint64_t _diskEvictions = 0;
  mutable uint64_t _diskErrors = 0;

  std::thread _writer;
};

} // namespace CesiumAsync
