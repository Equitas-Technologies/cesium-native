#include <CesiumJsonReader/JsonObjectJsonHandler.h>
#include <CesiumJsonReader/JsonReader.h>
#include <CesiumUtility/JsonValue.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace CesiumJsonReader;
using namespace CesiumUtility;

namespace {
ReadJsonResult<JsonValue> read(std::string_view json) {
  JsonObjectJsonHandler handler;
  std::span<const std::byte> bytes(
      reinterpret_cast<const std::byte*>(json.data()),
      json.size());
  return JsonReader::readJson(bytes, handler);
}

std::vector<std::string> keysOf(const JsonValue::Object& object) {
  std::vector<std::string> keys;
  for (const auto& [key, value] : object) {
    keys.push_back(key);
  }
  return keys;
}
} // namespace

TEST_CASE("JsonObjectJsonHandler") {
  SUBCASE("iterates object members in key order") {
    auto result = read(R"({"b": 1, "a": 2, "B": 3, "10": 4, "9": 5})");
    REQUIRE(result.value);
    const JsonValue::Object& object = result.value->getObject();
    CHECK(keysOf(object) == std::vector<std::string>{"10", "9", "B", "a", "b"});
    CHECK(object.find("a")->second.getUint64() == 2);
  }

  SUBCASE("keeps the last value of a repeated key") {
    auto result = read(R"({"a": 1, "b": 2, "a": 3})");
    REQUIRE(result.value);
    const JsonValue::Object& object = result.value->getObject();
    REQUIRE(object.size() == 2);
    CHECK(object.find("a")->second.getUint64() == 3);
    CHECK(object.find("b")->second.getUint64() == 2);
  }

  SUBCASE("keeps the last value of a repeated key that held an array") {
    // This used to append the second value to the first value's array and
    // leave the handler's stack out of step, crashing the reader.
    auto result = read(R"({"a": [1], "a": 2, "b": 3})");
    REQUIRE(result.value);
    const JsonValue::Object& object = result.value->getObject();
    REQUIRE(object.size() == 2);
    CHECK(object.find("a")->second.getUint64() == 2);
    CHECK(object.find("b")->second.getUint64() == 3);
  }

  SUBCASE("replaces a repeated key's object") {
    auto result = read(R"({"a": {"x": 1}, "a": {"y": 2}})");
    REQUIRE(result.value);
    const JsonValue::Object& a =
        result.value->getObject().find("a")->second.getObject();
    CHECK(keysOf(a) == std::vector<std::string>{"y"});
  }

  SUBCASE("reads objects nested in arrays and objects") {
    auto result = read(
        R"([{"b": 1, "a": 2}, {"c": [{"z": 1, "y": {"q": true, "p": null}}]}])");
    REQUIRE(result.value);
    const JsonValue::Array& array = result.value->getArray();
    REQUIRE(array.size() == 2);
    CHECK(keysOf(array[0].getObject()) == std::vector<std::string>{"a", "b"});
    const JsonValue::Object& inner =
        array[1].getObject().find("c")->second.getArray()[0].getObject();
    CHECK(keysOf(inner) == std::vector<std::string>{"y", "z"});
    CHECK(
        keysOf(inner.find("y")->second.getObject()) ==
        std::vector<std::string>{"p", "q"});
  }

  SUBCASE("reads an object with many unsorted keys") {
    const size_t count = 100000;
    std::string json = "{";
    for (size_t i = 0; i < count; ++i) {
      // Reverse order, so that every key would be inserted at the front.
      json += (i ? ",\"k" : "\"k") + std::to_string(count - i) +
              "\":" + std::to_string(count - i);
    }
    json += "}";
    auto result = read(json);
    REQUIRE(result.value);
    const JsonValue::Object& object = result.value->getObject();
    REQUIRE(object.size() == count);
    const std::string* pPrevious = nullptr;
    for (const auto& [key, value] : object) {
      if (pPrevious) {
        REQUIRE(*pPrevious < key);
      }
      REQUIRE(key == "k" + std::to_string(value.getUint64()));
      pPrevious = &key;
    }
  }

  SUBCASE("reports malformed JSON that ends inside an object") {
    auto result = read(R"({"a": {"c": 1, "b": )");
    CHECK(!result.value);
    CHECK(!result.errors.empty());
  }
}
