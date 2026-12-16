#include <Cesium3DTiles/FileFormat.h>

#include <rapidjson/document.h>

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace Cesium3DTiles {
namespace {

struct MagicAndType {
  std::string_view magic;
  FileFormat::Type type;
};

// The binary formats and their four-byte magic. With so few entries, a linear
// search is faster than hashing, and the table needs no initialization when
// the library is loaded.
constexpr std::array<MagicAndType, 6> magicAndTypes{{
    {"glTF", FileFormat::Type::GltfBinary},
    {"b3dm", FileFormat::Type::Batched3dModel},
    {"cmpt", FileFormat::Type::Composite},
    {"i3dm", FileFormat::Type::Instanced3DModel},
    {"pnts", FileFormat::Type::PointCloud},
    {"subt", FileFormat::Type::SubtreeBinary},
}};

constexpr FileFormat::Type typeFromMagic(std::string_view magic) noexcept {
  for (const MagicAndType& entry : magicAndTypes) {
    if (entry.magic == magic) {
      return entry.type;
    }
  }
  return FileFormat::Type::Unknown;
}

static_assert(typeFromMagic("b3dm") == FileFormat::Type::Batched3dModel);
static_assert(typeFromMagic("abcd") == FileFormat::Type::Unknown);

} // namespace

/*static*/ std::string
FileFormat::getMagic(const std::span<const std::byte>& data, size_t length) {
  if (data.size() < length) {
    return std::string();
  }
  return std::string(reinterpret_cast<const char*>(data.data()), length);
}

/*static*/ std::string FileFormat::getMagicForType(Type type) {
  for (const MagicAndType& entry : magicAndTypes) {
    if (entry.type == type) {
      return std::string(entry.magic);
    }
  }
  return std::string();
}

/*static*/ FileFormat::Type
FileFormat::getTypeFromMagic(const std::string& magic) {
  return typeFromMagic(magic);
}

/*static*/ FileFormat::Type
FileFormat::getBestFittingFormat(const rapidjson::Document& document) {
  if (document.IsNull() || !document.IsObject()) {
    return Type::Unknown;
  }

  if (document.FindMember("root") != document.MemberEnd()) {
    return Type::TilesetJson;
  }

  if (document.FindMember("asset") != document.MemberEnd()) {
    return Type::GltfJson;
  }

  if (document.FindMember("tileAvailability") != document.MemberEnd()) {
    return Type::SubtreeJson;
  }

  auto typeIt = document.FindMember("type");
  if (typeIt != document.MemberEnd() && typeIt->value.IsString()) {
    return Type::GeoJson;
  }

  auto formatIt = document.FindMember("format");
  if (formatIt != document.MemberEnd() && formatIt->value.IsString()) {
    return std::string(formatIt->value.GetString()) == "quantized-mesh-1.0"
               ? Type::LayerJson
               : Type::Unknown;
  }

  return Type::Unknown;
}

/*static*/ FileFormat::Type
FileFormat::getBestFittingFormat(const std::span<const std::byte>& data) {
  constexpr size_t magicLength = 4;
  if (data.size() < magicLength) {
    return Type::Unknown;
  }
  return typeFromMagic(std::string_view(
      reinterpret_cast<const char*>(data.data()),
      magicLength));
}

} // namespace Cesium3DTiles
