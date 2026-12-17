#include <CesiumUtility/ErrorList.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <utility>

TEST_CASE("ErrorList") {
  CesiumUtility::ErrorList errorList;

  SUBCASE("initially has no errors or warnings") {
    CHECK(errorList.errors.empty());
    CHECK(errorList.warnings.empty());
  }

  SUBCASE("can emplace error") {
    errorList.emplaceError("An error occurred");
    CHECK(errorList.errors.size() == 1);
    CHECK(errorList.errors[0] == "An error occurred");
    CHECK(errorList.warnings.empty());
  }

  SUBCASE("can emplace warning") {
    errorList.emplaceWarning("A warning occurred");
    CHECK(errorList.warnings.size() == 1);
    CHECK(errorList.warnings[0] == "A warning occurred");
    CHECK(errorList.errors.empty());
  }

  SUBCASE("formats as empty string when there are no errors or warnings") {
    std::string formatted = errorList.format("The prompt:");
    CHECK(formatted == "");
  }

  SUBCASE("formats one warning") {
    errorList.emplaceWarning("First warning");
    std::string formatted = errorList.format("The prompt:");
    CHECK(formatted == "The prompt:\n- [Warning] First warning");

    SUBCASE("formats multiple warnings") {
      errorList.emplaceWarning("Second warning");
      formatted = errorList.format("The prompt:");
      CHECK(
          formatted ==
          "The prompt:\n- [Warning] First warning\n- [Warning] Second warning");
    }
  }

  SUBCASE("formats one error") {
    errorList.emplaceError("First error");
    std::string formatted = errorList.format("The prompt:");
    CHECK(formatted == "The prompt:\n- [Error] First error");

    SUBCASE("formats multiple errors") {
      errorList.emplaceError("Second error");
      formatted = errorList.format("The prompt:");
      CHECK(
          formatted ==
          "The prompt:\n- [Error] First error\n- [Error] Second error");
    }
  }

  SUBCASE("formats one error and one warning") {
    errorList.emplaceError("First error");
    errorList.emplaceWarning("First warning");
    std::string formatted = errorList.format("The prompt:");
    CHECK(
        formatted ==
        "The prompt:\n- [Error] First error\n- [Warning] First warning");

    SUBCASE("formats multiple errors and warnings") {
      errorList.emplaceError("Second error");
      errorList.emplaceWarning("Second warning");
      formatted = errorList.format("The prompt:");
      CHECK(
          formatted ==
          "The prompt:\n- [Error] First error\n- [Error] Second error\n- "
          "[Warning] First warning\n- [Warning] Second warning");
    }
  }
}
TEST_CASE("ErrorList::merge keeps order and grows geometrically") {
  for (bool moveFrom : {false, true}) {
    CAPTURE(moveFrom);
    CesiumUtility::ErrorList errorList;
    const size_t count = 1000;
    size_t errorCapacityChanges = 0;
    size_t warningCapacityChanges = 0;
    for (size_t i = 0; i < count; ++i) {
      CesiumUtility::ErrorList other;
      other.emplaceError("error " + std::to_string(i));
      other.emplaceWarning("warning " + std::to_string(i));

      const size_t errorCapacity = errorList.errors.capacity();
      const size_t warningCapacity = errorList.warnings.capacity();
      if (moveFrom) {
        errorList.merge(std::move(other));
      } else {
        errorList.merge(other);
      }
      errorCapacityChanges += errorList.errors.capacity() != errorCapacity;
      warningCapacityChanges +=
          errorList.warnings.capacity() != warningCapacity;
    }

    REQUIRE(errorList.errors.size() == count);
    REQUIRE(errorList.warnings.size() == count);
    CHECK(errorList.errors.front() == "error 0");
    CHECK(errorList.errors.back() == "error 999");
    CHECK(errorList.warnings[500] == "warning 500");

    // Reallocating to exactly the needed size on every merge would change the
    // capacity 1000 times; geometric growth changes it about 10 to 20 times.
    CHECK(errorCapacityChanges < 40);
    CHECK(warningCapacityChanges < 40);
  }
}
