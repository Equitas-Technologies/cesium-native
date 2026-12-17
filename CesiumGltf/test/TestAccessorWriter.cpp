#include <CesiumGltf/Accessor.h>
#include <CesiumGltf/AccessorView.h>
#include <CesiumGltf/AccessorWriter.h>
#include <CesiumGltf/Buffer.h>
#include <CesiumGltf/BufferView.h>
#include <CesiumGltf/Model.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

using namespace CesiumGltf;

namespace {

Model makeUnsignedByteModel(bool normalized) {
  Model model;

  Buffer& buffer = model.buffers.emplace_back();
  buffer.cesium.data = {std::byte(1), std::byte(2), std::byte(3), std::byte(4)};
  buffer.byteLength = int64_t(buffer.cesium.data.size());

  BufferView& bufferView = model.bufferViews.emplace_back();
  bufferView.buffer = 0;
  bufferView.byteLength = buffer.byteLength;

  Accessor& accessor = model.accessors.emplace_back();
  accessor.bufferView = 0;
  accessor.componentType = Accessor::ComponentType::UNSIGNED_BYTE;
  accessor.type = Accessor::Type::SCALAR;
  accessor.count = 4;
  accessor.normalized = normalized;

  return model;
}

} // namespace

TEST_CASE("AccessorWriter") {
  SUBCASE("reports whether the accessor is normalized") {
    Model normalizedModel = makeUnsignedByteModel(true);
    AccessorWriter<uint8_t> normalizedWriter(normalizedModel, 0);
    REQUIRE(normalizedWriter.status() == AccessorViewStatus::Valid);
    CHECK(normalizedWriter.normalized());

    Model unnormalizedModel = makeUnsignedByteModel(false);
    AccessorWriter<uint8_t> unnormalizedWriter(unnormalizedModel, 0);
    REQUIRE(unnormalizedWriter.status() == AccessorViewStatus::Valid);
    CHECK(!unnormalizedWriter.normalized());
  }

  SUBCASE("writes through to the buffer") {
    Model model = makeUnsignedByteModel(false);
    AccessorWriter<uint8_t> writer(model, 0);
    REQUIRE(writer.status() == AccessorViewStatus::Valid);
    CHECK(writer.size() == 4);

    writer[2] = 200;

    CHECK(model.buffers[0].cesium.data[2] == std::byte(200));
    CHECK(AccessorView<uint8_t>(model, 0)[2] == 200);
  }
}
