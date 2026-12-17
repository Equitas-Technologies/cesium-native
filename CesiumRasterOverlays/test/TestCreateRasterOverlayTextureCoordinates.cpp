#include <CesiumGeospatial/Cartographic.h>
#include <CesiumGeospatial/Ellipsoid.h>
#include <CesiumGeospatial/GeographicProjection.h>
#include <CesiumGeospatial/Projection.h>
#include <CesiumGeospatial/WebMercatorProjection.h>
#include <CesiumGltf/Accessor.h>
#include <CesiumGltf/AccessorView.h>
#include <CesiumGltf/Buffer.h>
#include <CesiumGltf/BufferView.h>
#include <CesiumGltf/Mesh.h>
#include <CesiumGltf/MeshPrimitive.h>
#include <CesiumGltf/Model.h>
#include <CesiumGltf/Node.h>
#include <CesiumRasterOverlays/RasterOverlayDetails.h>
#include <CesiumRasterOverlays/RasterOverlayUtilities.h>

#include <doctest/doctest.h>
#include <glm/ext/matrix_double4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_double3.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using namespace CesiumGeospatial;
using namespace CesiumGltf;
using namespace CesiumRasterOverlays;

namespace {

// Adds a triangle with its own position accessor, offset by `index` meters.
void addTrianglePrimitive(Model& model, Mesh& mesh, int32_t index) {
  const float offset = static_cast<float>(index);
  const std::vector<glm::vec3> positions{
      {offset, 0.0f, 0.0f},
      {offset + 1.0f, 0.0f, 0.0f},
      {offset, 0.0f, -1.0f}};

  Buffer& buffer = model.buffers.emplace_back();
  buffer.cesium.data.resize(positions.size() * sizeof(glm::vec3));
  std::memcpy(
      buffer.cesium.data.data(),
      positions.data(),
      buffer.cesium.data.size());
  buffer.byteLength = static_cast<int64_t>(buffer.cesium.data.size());

  BufferView& bufferView = model.bufferViews.emplace_back();
  bufferView.buffer = static_cast<int32_t>(model.buffers.size() - 1);
  bufferView.byteLength = buffer.byteLength;

  Accessor& accessor = model.accessors.emplace_back();
  accessor.bufferView = static_cast<int32_t>(model.bufferViews.size() - 1);
  accessor.componentType = Accessor::ComponentType::FLOAT;
  accessor.type = Accessor::Type::VEC3;
  accessor.count = static_cast<int64_t>(positions.size());
  accessor.min = {offset, 0.0, -1.0};
  accessor.max = {offset + 1.0, 0.0, 0.0};

  MeshPrimitive& primitive = mesh.primitives.emplace_back();
  primitive.attributes["POSITION"] =
      static_cast<int32_t>(model.accessors.size() - 1);
}

} // namespace

TEST_CASE("createRasterOverlayTextureCoordinates with many primitives") {
  // Each primitive adds a buffer, buffer view and accessor per projection
  // while it writes through references to the ones it has just added, so this
  // checks that those references stay valid as the model's vectors grow.
  const int32_t primitiveCount = 300;

  Model model;
  Mesh& mesh = model.meshes.emplace_back();
  for (int32_t i = 0; i < primitiveCount; ++i) {
    addTrianglePrimitive(model, mesh, i);
  }
  model.nodes.emplace_back().mesh = 0;

  const glm::dvec3 center = Ellipsoid::WGS84.cartographicToCartesian(
      Cartographic::fromDegrees(10.0, 45.0, 0.0));
  const glm::dmat4 modelToEcef = glm::translate(glm::dmat4(1.0), center);

  std::optional<RasterOverlayDetails> details =
      RasterOverlayUtilities::createRasterOverlayTextureCoordinates(
          model,
          modelToEcef,
          std::nullopt,
          {Projection(GeographicProjection()),
           Projection(WebMercatorProjection())},
          false,
          "_CESIUMOVERLAY_",
          0);
  REQUIRE(details);
  REQUIRE(details->rasterOverlayProjections.size() == 2);

  REQUIRE(mesh.primitives.size() == size_t(primitiveCount));
  for (const MeshPrimitive& primitive : model.meshes[0].primitives) {
    for (const std::string name : {"_CESIUMOVERLAY_0", "_CESIUMOVERLAY_1"}) {
      auto it = primitive.attributes.find(name);
      REQUIRE(it != primitive.attributes.end());

      AccessorView<glm::vec2> uvs(model, it->second);
      REQUIRE(uvs.status() == AccessorViewStatus::Valid);
      REQUIRE(uvs.size() == 3);
      for (int64_t i = 0; i < uvs.size(); ++i) {
        CHECK(uvs[i].x >= 0.0f);
        CHECK(uvs[i].x <= 1.0f);
        CHECK(uvs[i].y >= 0.0f);
        CHECK(uvs[i].y <= 1.0f);
      }
    }
  }

  // The primitives are laid out along a line 300 m long, so the first and the
  // last are at opposite sides of the tile.
  AccessorView<glm::vec2> first(
      model,
      model.meshes[0].primitives.front().attributes.at("_CESIUMOVERLAY_0"));
  AccessorView<glm::vec2> last(
      model,
      model.meshes[0].primitives.back().attributes.at("_CESIUMOVERLAY_0"));
  CHECK(std::abs(first[0].x - last[1].x) > 0.95f);
}
