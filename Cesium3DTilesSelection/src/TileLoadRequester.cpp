#include "TilesetContentManager.h"

#include <Cesium3DTilesSelection/TileLoadRequester.h>
#include <CesiumUtility/Assert.h>

#include <utility>

namespace Cesium3DTilesSelection {

void TileLoadRequester::unregister() noexcept {
  if (this->_pTilesetContentManager) {
    this->_pTilesetContentManager->unregisterTileRequester(*this);
    this->_pTilesetContentManager.reset();
  }
}

bool TileLoadRequester::isRegistered() const noexcept {
  return this->_pTilesetContentManager != nullptr;
}

TileLoadRequester::TileLoadRequester() noexcept
    : _pTilesetContentManager(nullptr) {}

TileLoadRequester::TileLoadRequester(const TileLoadRequester& /*rhs*/) noexcept
    : _pTilesetContentManager(nullptr) {
  // A copy is not automatically registered with the content manager.
}

TileLoadRequester::TileLoadRequester(TileLoadRequester&& rhs) noexcept
    : _pTilesetContentManager(nullptr) {
  // Register this instance before unregistering rhs. Taking rhs's manager
  // pointer first would make registerTileRequester treat this instance as
  // already registered, so it would never be added to the manager's list.
  if (rhs._pTilesetContentManager) {
    rhs._pTilesetContentManager->registerTileRequester(*this);
    rhs.unregister();
  }
}

TileLoadRequester::~TileLoadRequester() noexcept { this->unregister(); }

} // namespace Cesium3DTilesSelection
