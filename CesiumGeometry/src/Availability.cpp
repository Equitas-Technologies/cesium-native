
#include <CesiumGeometry/Availability.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numeric>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace CesiumGeometry {

namespace AvailabilityUtilities {
uint8_t countOnesInByte(uint8_t _byte) {
  return static_cast<uint8_t>(std::popcount(_byte));
}

uint32_t countOnesInBuffer(std::span<const std::byte> buffer) {
  return std::transform_reduce(
      buffer.begin(),
      buffer.end(),
      uint32_t{0},
      std::plus<>{},
      [](std::byte byte) {
        return static_cast<uint32_t>(std::popcount(static_cast<uint8_t>(byte)));
      });
}
} // namespace AvailabilityUtilities

AvailabilityNode::AvailabilityNode() noexcept
    : subtree(std::nullopt), childNodes() {}

void AvailabilityNode::setLoadedSubtree(
    AvailabilitySubtree&& subtree_,
    uint32_t maxChildrenSubtrees) noexcept {
  this->subtree = std::make_optional<AvailabilitySubtree>(std::move(subtree_));

  AvailabilityAccessor subtreeAvailabilityAccessor(
      this->subtree->subtreeAvailability,
      *this->subtree);

  size_t childNodesCount = 0;
  if (subtreeAvailabilityAccessor.isConstant()) {
    if (subtreeAvailabilityAccessor.getConstant()) {
      childNodesCount = maxChildrenSubtrees;
    }
  } else if (subtreeAvailabilityAccessor.isBufferView()) {
    childNodesCount = AvailabilityUtilities::countOnesInBuffer(
        subtreeAvailabilityAccessor.getBufferAccessor());
  } else {
    return;
  }

  this->childNodes.resize(childNodesCount);
}

AvailabilityAccessor::AvailabilityAccessor(
    const AvailabilityView& view,
    const AvailabilitySubtree& subtree) noexcept
    : pBufferView(std::get_if<SubtreeBufferView>(&view)),
      pConstant(std::get_if<ConstantAvailability>(&view)) {
  if (this->pBufferView) {
    if (this->pBufferView->buffer < subtree.buffers.size()) {
      const std::vector<std::byte>& buffer =
          subtree.buffers[this->pBufferView->buffer];
      if (this->pBufferView->byteOffset + this->pBufferView->byteLength <=
          buffer.size()) {
        this->bufferAccessor = std::span<const std::byte>(
            reinterpret_cast<const std::byte*>(buffer.data()) +
                this->pBufferView->byteOffset,
            this->pBufferView->byteLength);
      }
    }
  }
}

} // namespace CesiumGeometry
