#pragma once

#include <CesiumJsonReader/IntegerJsonHandler.h>
#include <CesiumJsonReader/Library.h>
#include <CesiumJsonReader/ObjectJsonHandler.h>
#include <CesiumUtility/Assert.h>

#include <itlib/flat_map.hpp>

#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace CesiumJsonReader {
/**
 * @brief Reads the keys and values of a JSON object into a
 * `std::map<std::string, T>`, an `std::unordered_map<std::string, T>` or an
 * `itlib::flat_map<std::string, T>`, such as
 * @ref CesiumUtility::JsonValue::Object.
 *
 * @tparam T The type of values in the map.
 * @tparam THandler The type of the \ref IJsonHandler to handle the map values.
 */
template <typename T, typename THandler>
class CESIUMJSONREADER_API DictionaryJsonHandler : public ObjectJsonHandler {
public:
  /**
   * @brief Creates a new \ref DictionaryJsonHandler, passing the specified
   * arguments to the constructor of THandler.
   */
  template <typename... Ts>
  DictionaryJsonHandler(Ts&&... args) noexcept
      : ObjectJsonHandler(), _item(std::forward<Ts>(args)...) {}

  /**
   * @brief Resets the parent of this \ref IJsonHandler and sets the destination
   * pointer of this handler to an `std::unordered_map<std::string, T>`.
   *
   * @warning Technically, there is no reason why you can't call `reset` twice
   * on the same \ref DictionaryJsonHandler, once with an `std::map` and once
   * with an `std::unordered_map`. In practice, if a pointer to an
   * `std::unordered_map` is present, it will always be used as the destination
   * and the pointer to an `std::map` will be ignored.
   */
  void reset(
      IJsonHandler* pParent,
      std::unordered_map<std::string, T>* pDictionary) {
    ObjectJsonHandler::reset(pParent);
    this->_pDictionary1 = pDictionary;
  }

  /**
   * @brief Resets the parent of this \ref IJsonHandler and sets the destination
   * pointer of this handler to an `std::map<std::string, T>`.
   */
  void reset(IJsonHandler* pParent, std::map<std::string, T>* pDictionary) {
    ObjectJsonHandler::reset(pParent);
    this->_pDictionary2 = pDictionary;
  }

  /**
   * @brief Resets the parent ef IJsonHandler of this handler, and the
   * pointer to its destination flat map.
   *
   * The properties are collected as they are read and sorted into the map
   * when the JSON object ends, which takes O(n log n) time where inserting
   * each one into the sorted map would take O(n²). If a key is repeated, the
   * last value is kept.
   */
  void
  reset(IJsonHandler* pParent, itlib::flat_map<std::string, T>* pDictionary) {
    ObjectJsonHandler::reset(pParent);
    this->_pDictionary3 = pDictionary;
    this->_pending.clear();
  }

  /** @copydoc IJsonHandler::readObjectKey */
  virtual IJsonHandler* readObjectKey(const std::string_view& str) override {
    CESIUM_ASSERT(
        this->_pDictionary1 || this->_pDictionary2 || this->_pDictionary3);

    if (this->_pDictionary3) {
      // Nothing is added to this vector while its last value is being read,
      // so the key and value pointers stay valid for as long as they're used.
      auto& member = this->_pending.emplace_back(std::string(str), T());
      return this->property(member.first.c_str(), this->_item, member.second);
    }

    if (this->_pDictionary1) {
      auto it = this->_pDictionary1->emplace(str, T()).first;

      return this->property(it->first.c_str(), this->_item, it->second);
    }

    auto it = this->_pDictionary2->emplace(str, T()).first;

    return this->property(it->first.c_str(), this->_item, it->second);
  }

  /**
   * @copydoc ObjectJsonHandler::readObjectEnd
   */
  virtual IJsonHandler* readObjectEnd() override {
    IJsonHandler* pNext = ObjectJsonHandler::readObjectEnd();
    if (this->_pDictionary3) {
      // Values are read by THandler, so this is always the end of the
      // dictionary itself.
      std::stable_sort(
          this->_pending.begin(),
          this->_pending.end(),
          [](const std::pair<std::string, T>& a,
             const std::pair<std::string, T>& b) { return a.first < b.first; });
      std::vector<std::pair<std::string, T>> sorted;
      sorted.reserve(this->_pending.size());
      for (size_t i = 0; i < this->_pending.size(); ++i) {
        if (i + 1 < this->_pending.size() &&
            this->_pending[i + 1].first == this->_pending[i].first) {
          continue;
        }
        sorted.emplace_back(std::move(this->_pending[i]));
      }
      this->_pending.clear();
      *this->_pDictionary3 = itlib::flat_map<std::string, T>(
          std::move(sorted),
          itlib::flat_map_ready_tag{});
    }
    return pNext;
  }

private:
  std::unordered_map<std::string, T>* _pDictionary1 = nullptr;
  std::map<std::string, T>* _pDictionary2 = nullptr;
  itlib::flat_map<std::string, T>* _pDictionary3 = nullptr;
  std::vector<std::pair<std::string, T>> _pending;
  THandler _item;
};
} // namespace CesiumJsonReader
