#include <CesiumJsonReader/IJsonHandler.h>
#include <CesiumJsonReader/JsonHandler.h>
#include <CesiumJsonReader/JsonObjectJsonHandler.h>
#include <CesiumUtility/JsonValue.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace CesiumJsonReader {
namespace {
template <typename T>
void addOrReplace(CesiumUtility::JsonValue& json, T value) {
  CesiumUtility::JsonValue::Array* pArray =
      std::get_if<CesiumUtility::JsonValue::Array>(&json.value);
  if (pArray) {
    pArray->emplace_back(value);
  } else {
    json = value;
  }
}
} // namespace

JsonObjectJsonHandler::JsonObjectJsonHandler() noexcept : JsonHandler() {}

void JsonObjectJsonHandler::reset(
    IJsonHandler* pParent,
    CesiumUtility::JsonValue* pValue) {
  JsonHandler::reset(pParent);
  // The value read replaces whatever the destination held. Otherwise a
  // repeated key whose earlier value was an array, read through a dictionary
  // or an object's unknown properties, would have the new value appended to
  // that array, leaving this handler's stack out of step with the JSON.
  *pValue = CesiumUtility::JsonValue();
  this->_stack.clear();
  this->_stack.push_back(pValue);
  this->_pendingObjects.clear();
}

IJsonHandler* JsonObjectJsonHandler::readNull() {
  addOrReplace(*this->_stack.back(), CesiumUtility::JsonValue::Null());
  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readBool(bool b) {
  addOrReplace(*this->_stack.back(), b);
  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readInt32(int32_t i) {
  addOrReplace(*this->_stack.back(), std::int64_t(i));
  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readUint32(uint32_t i) {
  addOrReplace(*this->_stack.back(), std::uint64_t(i));
  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readInt64(int64_t i) {
  addOrReplace(*this->_stack.back(), i);
  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readUint64(uint64_t i) {
  addOrReplace(*this->_stack.back(), i);
  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readDouble(double d) {
  addOrReplace(*this->_stack.back(), d);
  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readString(const std::string_view& str) {
  CesiumUtility::JsonValue& current = *this->_stack.back();
  CesiumUtility::JsonValue::Array* pArray =
      std::get_if<CesiumUtility::JsonValue::Array>(&current.value);
  if (pArray) {
    pArray->emplace_back(std::string(str));
  } else {
    current = std::string(str);
  }

  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readObjectStart() {
  CesiumUtility::JsonValue& current = *this->_stack.back();
  CesiumUtility::JsonValue::Array* pArray =
      std::get_if<CesiumUtility::JsonValue::Array>(&current.value);
  if (pArray) {
    CesiumUtility::JsonValue& newObject =
        pArray->emplace_back(CesiumUtility::JsonValue::Object());
    this->_stack.emplace_back(&newObject);
  } else {
    current = CesiumUtility::JsonValue::Object();
  }

  // Moving a vector keeps its elements where they are, so the stack's
  // pointers into outer objects' properties survive this reallocating.
  this->_pendingObjects.emplace_back();

  return this;
}

IJsonHandler*
JsonObjectJsonHandler::readObjectKey(const std::string_view& str) {
  // Each occurrence of a repeated key gets its own value, and the last one is
  // kept when the object ends, as when each value replaced the one before.
  auto& members = this->_pendingObjects.back();
  members.emplace_back(std::string(str), CesiumUtility::JsonValue());
  this->_stack.push_back(&members.back().second);
  return this;
}

IJsonHandler* JsonObjectJsonHandler::readObjectEnd() {
  *this->_stack.back() = CesiumUtility::JsonValue::objectFromMembers(
      std::move(this->_pendingObjects.back()),
      CesiumUtility::JsonValue::DuplicateKeys::KeepLast);
  this->_pendingObjects.pop_back();
  return this->doneElement();
}

IJsonHandler* JsonObjectJsonHandler::readArrayStart() {
  CesiumUtility::JsonValue& current = *this->_stack.back();
  CesiumUtility::JsonValue::Array* pArray =
      std::get_if<CesiumUtility::JsonValue::Array>(&current.value);
  if (pArray) {
    CesiumUtility::JsonValue& newArray =
        pArray->emplace_back(CesiumUtility::JsonValue::Array());
    this->_stack.emplace_back(&newArray);
  } else {
    current = CesiumUtility::JsonValue::Array();
  }

  return this;
}

IJsonHandler* JsonObjectJsonHandler::readArrayEnd() {
  this->_stack.pop_back();
  return this->_stack.empty() ? this->parent() : this;
}

IJsonHandler* JsonObjectJsonHandler::doneElement() {
  CesiumUtility::JsonValue& current = *this->_stack.back();
  CesiumUtility::JsonValue::Array* pArray =
      std::get_if<CesiumUtility::JsonValue::Array>(&current.value);
  if (!pArray) {
    this->_stack.pop_back();
    return this->_stack.empty() ? this->parent() : this;
  }
  return this;
}
} // namespace CesiumJsonReader
