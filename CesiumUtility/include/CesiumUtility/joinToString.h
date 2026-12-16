#pragma once

#include <numeric>
#include <string>

namespace CesiumUtility {
/**
 * @brief Joins multiple elements together into a string, separated by a given
 * separator.
 *
 * @tparam TIterator The type of the collection iterator.
 * @param begin An iterator referring to the first element to join.
 * @param end An iterator referring to one past the last element to join.
 * @param separator The string to use to separate successive elements.
 * @return The joined string.
 */
template <class TIterator>
std::string
joinToString(TIterator begin, TIterator end, const std::string& separator) {
  if (begin == end)
    return std::string();

  std::string first = *begin;

  // std::accumulate moves the running string into the lambda on every step,
  // so appending to it in place keeps the join linear. Building a new string
  // each time with `acc + separator + element` copied everything joined so
  // far, making it quadratic.
  return std::accumulate(
      ++begin,
      end,
      std::move(first),
      [&separator](std::string acc, const std::string& element) {
        acc += separator;
        acc += element;
        return acc;
      });
}

/**
 * @brief Joins multiple elements together into a string, separated by a given
 * separator.
 *
 * @tparam TIterator The type of the collection iterator.
 * @param collection The collection of elements to be joined.
 * @param separator The string to use to separate successive elements.
 * @return The joined string.
 */
template <class TCollection>
std::string
joinToString(const TCollection& collection, const std::string& separator) {
  return joinToString(collection.cbegin(), collection.cend(), separator);
}
} // namespace CesiumUtility
