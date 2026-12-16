#include <CesiumGltf/Accessor.h>
#include <CesiumGltf/Buffer.h>
#include <CesiumGltf/BufferView.h>
#include <CesiumGltf/Image.h>
#include <CesiumGltf/Material.h>
#include <CesiumGltf/Mesh.h>
#include <CesiumGltf/MeshPrimitive.h>
#include <CesiumGltf/Model.h>
#include <CesiumGltf/NamedObject.h>
#include <CesiumGltf/Node.h>
#include <CesiumUtility/ExtensibleObject.h>
#include <CesiumUtility/JsonValue.h>

#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

using namespace CesiumGltf;
using namespace CesiumUtility;

namespace {

// std::vector moves its elements when it reallocates only if their move
// constructor is noexcept (std::move_if_noexcept). Otherwise it copies them,
// which for glTF types means deep-copying every name, extension and extra.
template <typename T> void checkNothrowMove(const char* name) {
  INFO(std::string(name));
  CHECK(std::is_nothrow_move_constructible_v<T>);
  CHECK(std::is_nothrow_move_assignable_v<T>);
}

// A string long enough to defeat the small string optimization, so its
// characters live on the heap and keep their address when the string moves.
std::string longString() { return std::string(64, 'x'); }

constexpr size_t benchmarkCount = 100000;

} // namespace

TEST_CASE("JsonValue and glTF types are nothrow movable") {
  checkNothrowMove<JsonValue>("JsonValue");
  // JsonValue::Object is a std::map, which is not nothrow movable with MSVC.
  // The types that hold one declare noexcept moves themselves.
  checkNothrowMove<JsonValue::Array>("JsonValue::Array");
  checkNothrowMove<ExtensibleObject>("ExtensibleObject");
  checkNothrowMove<NamedObject>("NamedObject");
  checkNothrowMove<Accessor>("Accessor");
  checkNothrowMove<Buffer>("Buffer");
  checkNothrowMove<BufferView>("BufferView");
  checkNothrowMove<Image>("Image");
  checkNothrowMove<Material>("Material");
  checkNothrowMove<Mesh>("Mesh");
  checkNothrowMove<MeshPrimitive>("MeshPrimitive");
  checkNothrowMove<Node>("Node");
  checkNothrowMove<Model>("Model");
}

TEST_CASE("std::vector reallocation moves elements instead of copying them") {
  SUBCASE("JsonValue") {
    std::vector<JsonValue> values;
    values.emplace_back(longString());
    const char* pBefore = values[0].getString().data();
    values.reserve(values.capacity() * 2 + 1);
    CHECK(values[0].getString().data() == pBefore);
  }

  SUBCASE("Node") {
    std::vector<Node> nodes(1);
    nodes[0].name = longString();
    const char* pBefore = nodes[0].name.data();
    nodes.reserve(nodes.capacity() * 2 + 1);
    CHECK(nodes[0].name.data() == pBefore);
  }

  SUBCASE("MeshPrimitive") {
    std::vector<MeshPrimitive> primitives(1);
    primitives[0].attributes.emplace(longString(), 0);
    const char* pBefore = primitives[0].attributes.begin()->first.data();
    primitives.reserve(primitives.capacity() * 2 + 1);
    CHECK(primitives[0].attributes.begin()->first.data() == pBefore);
  }
}

TEST_CASE("std::vector growth of glTF types benchmark" * doctest::skip()) {
  using Clock = std::chrono::steady_clock;

  const auto timeGrowth = [](const char* name, auto makeElement) {
    using T = decltype(makeElement());
    double totalMs = 0.0;
    constexpr int repetitions = 5;
    for (int i = 0; i < repetitions; ++i) {
      std::vector<T> elements;
      const auto start = Clock::now();
      for (size_t j = 0; j < benchmarkCount; ++j) {
        elements.push_back(makeElement());
      }
      totalMs += std::chrono::duration<double, std::milli>(Clock::now() - start)
                     .count();
    }
    std::ostringstream message;
    message << name << ": " << totalMs / repetitions << " ms to push_back "
            << benchmarkCount << " elements (nothrow move: "
            << std::is_nothrow_move_constructible_v<T> << ")";
    MESSAGE(message.str());
  };

  timeGrowth("JsonValue (object)", [] {
    return JsonValue(JsonValue::Object{{"name", longString()}, {"value", 1.0}});
  });

  timeGrowth("Node", [] {
    Node node;
    node.name = longString();
    node.extras.emplace("key", longString());
    node.children = {1, 2, 3};
    return node;
  });

  timeGrowth("MeshPrimitive", [] {
    MeshPrimitive primitive;
    primitive.attributes = {{"POSITION", 0}, {"NORMAL", 1}, {"TEXCOORD_0", 2}};
    primitive.extras.emplace("key", longString());
    return primitive;
  });
}
