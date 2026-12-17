#include <CesiumUtility/ErrorList.h>

#include <iterator>
#include <string>
#include <utility>

namespace CesiumUtility {

/*static*/ ErrorList ErrorList::error(std::string errorMessage) {
  return ErrorList{{std::move(errorMessage)}, {}};
}

/*static*/ ErrorList ErrorList::warning(std::string warningMessage) {
  return ErrorList{{}, {std::move(warningMessage)}};
}

void ErrorList::merge(const ErrorList& errorList) {
  errors.insert(errors.end(), errorList.errors.begin(), errorList.errors.end());
  warnings.insert(
      warnings.end(),
      errorList.warnings.begin(),
      errorList.warnings.end());
}

void ErrorList::merge(ErrorList&& errorList) {
  // A range insert grows the vector geometrically. Reserving exactly
  // size() + n here would reallocate on every merge.
  errors.insert(
      errors.end(),
      std::make_move_iterator(errorList.errors.begin()),
      std::make_move_iterator(errorList.errors.end()));
  warnings.insert(
      warnings.end(),
      std::make_move_iterator(errorList.warnings.begin()),
      std::make_move_iterator(errorList.warnings.end()));
}

bool ErrorList::hasErrors() const noexcept { return !errors.empty(); }

ErrorList::operator bool() const noexcept { return hasErrors(); }

} // namespace CesiumUtility
