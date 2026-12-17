#include <CesiumUtility/JsonValue.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace CesiumUtility;

static_assert(std::is_nothrow_move_constructible_v<JsonValue::Object>);
static_assert(std::is_nothrow_move_assignable_v<JsonValue::Object>);
static_assert(std::is_nothrow_move_constructible_v<JsonValue>);
static_assert(std::is_nothrow_move_assignable_v<JsonValue>);

namespace {
std::vector<std::pair<std::string, JsonValue>> unsortedMembers() {
  std::vector<std::pair<std::string, JsonValue>> members;
  members.emplace_back("c", std::int64_t(1));
  members.emplace_back("a", std::int64_t(2));
  members.emplace_back("c", std::int64_t(3));
  members.emplace_back("b", std::int64_t(4));
  members.emplace_back("c", std::int64_t(5));
  members.emplace_back("a", std::int64_t(6));
  return members;
}

std::vector<std::pair<std::string, std::int64_t>>
contents(const JsonValue::Object& object) {
  std::vector<std::pair<std::string, std::int64_t>> result;
  for (const auto& [key, value] : object) {
    result.emplace_back(key, value.getInt64());
  }
  return result;
}
} // namespace

TEST_CASE("JsonValue::objectFromMembers") {
  using Contents = std::vector<std::pair<std::string, std::int64_t>>;

  SUBCASE("sorts the properties and keeps the first value of each key") {
    JsonValue::Object object = JsonValue::objectFromMembers(
        unsortedMembers(),
        JsonValue::DuplicateKeys::KeepFirst);
    CHECK(contents(object) == Contents{{"a", 2}, {"b", 4}, {"c", 1}});
  }

  SUBCASE("sorts the properties and keeps the last value of each key") {
    JsonValue::Object object = JsonValue::objectFromMembers(
        unsortedMembers(),
        JsonValue::DuplicateKeys::KeepLast);
    CHECK(contents(object) == Contents{{"a", 6}, {"b", 4}, {"c", 5}});
  }

  SUBCASE("handles no properties") {
    CHECK(
        JsonValue::objectFromMembers({}, JsonValue::DuplicateKeys::KeepLast)
            .empty());
  }

  SUBCASE("finds properties by key") {
    JsonValue::Object object = JsonValue::objectFromMembers(
        unsortedMembers(),
        JsonValue::DuplicateKeys::KeepLast);
    CHECK(object.find("b")->second.getInt64() == 4);
    CHECK(object.find(std::string("c"))->second.getInt64() == 5);
    CHECK(object.find("d") == object.end());
  }
}

TEST_CASE("JsonValue object initializer list keeps the first value of a key") {
  // A braced list alone is ambiguous with the array constructor.
  JsonValue value(
      std::initializer_list<std::pair<const std::string, JsonValue>>{
          {"b", 1},
          {"a", 2},
          {"b", 3}});
  REQUIRE(value.isObject());
  const JsonValue::Object& object = value.getObject();
  REQUIRE(object.size() == 2);
  CHECK(object.begin()->first == "a");
  CHECK(object.find("b")->second.getSafeNumberOrDefault<std::int64_t>(0) == 1);
}
