#include <CesiumAsync/Future.h>
#include <CesiumGltfConverters/CmptToGltfConverter.h>
#include <CesiumGltfConverters/GltfConverterResult.h>
#include <CesiumGltfConverters/GltfConverters.h>
#include <CesiumGltfReader/GltfReader.h>

#include <fmt/format.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <utility>
#include <vector>

namespace CesiumGltfConverters {
namespace {
struct CmptHeader {
  char magic[4];
  uint32_t version;
  uint32_t byteLength;
  uint32_t tilesLength;
};

struct InnerHeader {
  char magic[4];
  uint32_t version;
  uint32_t byteLength;
};

static_assert(sizeof(CmptHeader) == 16);
static_assert(sizeof(InnerHeader) == 12);
} // namespace

CesiumAsync::Future<GltfConverterResult> CmptToGltfConverter::convert(
    const std::span<const std::byte>& cmptBinary,
    const CesiumGltfReader::GltfReaderOptions& options,
    const AssetFetcher& assetFetcher) {
  GltfConverterResult result;
  if (cmptBinary.size() < sizeof(CmptHeader)) {
    result.errors.emplaceWarning("Composite tile must be at least 16 bytes.");
    return assetFetcher.asyncSystem.createResolvedFuture(std::move(result));
  }

  // Copy the header out: tiles embedded in a composite tile can start at any
  // byte offset, so reading it in place may be misaligned.
  CmptHeader headerCopy;
  std::memcpy(&headerCopy, cmptBinary.data(), sizeof(CmptHeader));
  const CmptHeader* pHeader = &headerCopy;
  if (std::string(pHeader->magic, 4) != "cmpt") {
    result.errors.emplaceWarning(
        "Composite tile does not have the expected magic vaue 'cmpt'.");
    return assetFetcher.asyncSystem.createResolvedFuture(std::move(result));
  }

  if (pHeader->version != 1) {
    result.errors.emplaceWarning(fmt::format(
        "Unsupported composite tile version {}.",
        pHeader->version));
    return assetFetcher.asyncSystem.createResolvedFuture(std::move(result));
  }

  if (pHeader->byteLength > cmptBinary.size()) {
    result.errors.emplaceWarning(fmt::format(
        "Composite tile byteLength is {} but only {} bytes are available.",
        pHeader->byteLength,
        cmptBinary.size()));
    return assetFetcher.asyncSystem.createResolvedFuture(std::move(result));
  }

  std::vector<CesiumAsync::Future<GltfConverterResult>> innerTiles;
  uint32_t pos = sizeof(CmptHeader);

  for (uint32_t i = 0; i < pHeader->tilesLength && pos < pHeader->byteLength;
       ++i) {
    if (sizeof(InnerHeader) > pHeader->byteLength - pos) {
      result.errors.emplaceWarning(
          "Composite tile ends before all embedded tiles could be read.");
      break;
    }

    // Inner tiles may start at any byte offset, so copy the header out rather
    // than reading it in place.
    InnerHeader inner;
    std::memcpy(&inner, cmptBinary.data() + pos, sizeof(InnerHeader));
    if (inner.byteLength < sizeof(InnerHeader)) {
      result.errors.emplaceWarning(
          "Composite tile contains an embedded tile with an invalid "
          "byteLength.");
      break;
    }
    if (inner.byteLength > pHeader->byteLength - pos) {
      result.errors.emplaceWarning(
          "Composite tile ends before all embedded tiles could be read.");
      break;
    }

    const std::span<const std::byte> innerData(
        cmptBinary.data() + pos,
        inner.byteLength);

    pos += inner.byteLength;

    innerTiles.emplace_back(
        GltfConverters::convert(innerData, options, assetFetcher));
  }

  uint32_t tilesLength = pHeader->tilesLength;
  if (innerTiles.empty()) {
    if (tilesLength > 0) {
      result.errors.emplaceWarning(
          "Composite tile does not contain any loadable inner "
          "tiles.");
    }
    return assetFetcher.asyncSystem.createResolvedFuture(std::move(result));
  }

  return assetFetcher.asyncSystem.all(std::move(innerTiles))
      .thenImmediately([](std::vector<GltfConverterResult>&& innerResults) {
        if (innerResults.size() == 1) {
          return std::move(innerResults[0]);
        }
        GltfConverterResult cmptResult;
        for (auto& innerTile : innerResults) {
          if (innerTile.model) {
            if (cmptResult.model) {
              cmptResult.model->merge(std::move(*innerTile.model));
            } else {
              cmptResult.model = std::move(innerTile.model);
            }
          }
          cmptResult.errors.merge(innerTile.errors);
        }
        return cmptResult;
      });
}
} // namespace CesiumGltfConverters
