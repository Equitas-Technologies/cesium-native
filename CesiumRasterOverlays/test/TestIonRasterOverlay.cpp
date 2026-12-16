#include <CesiumAsync/AsyncSystem.h>
#include <CesiumAsync/HttpHeaders.h>
#include <CesiumGeospatial/Ellipsoid.h>
#include <CesiumNativeTests/SimpleAssetAccessor.h>
#include <CesiumNativeTests/SimpleAssetRequest.h>
#include <CesiumNativeTests/SimpleAssetResponse.h>
#include <CesiumNativeTests/SimpleTaskProcessor.h>
#include <CesiumNativeTests/readFile.h>
#include <CesiumNativeTests/waitForFuture.h>
#include <CesiumRasterOverlays/ActivatedRasterOverlay.h>
#include <CesiumRasterOverlays/IonRasterOverlay.h>
#include <CesiumRasterOverlays/RasterOverlayExternals.h>
#include <CesiumRasterOverlays/RasterOverlayTile.h>
#include <CesiumRasterOverlays/RasterOverlayTileProvider.h>
#include <CesiumUtility/CreditReferencer.h>
#include <CesiumUtility/CreditSystem.h>
#include <CesiumUtility/IntrusivePointer.h>
#include <CesiumUtility/StringHelpers.h>

#include <doctest/doctest.h>
#include <glm/ext/vector_double2.hpp>
#include <spdlog/spdlog.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace CesiumAsync;
using namespace CesiumNativeTests;
using namespace CesiumRasterOverlays;
using namespace CesiumUtility;

namespace {

std::shared_ptr<SimpleAssetRequest>
makeRequest(const std::string& url, std::vector<std::byte>&& data) {
  return std::make_shared<SimpleAssetRequest>(
      "GET",
      url,
      HttpHeaders{},
      std::make_unique<SimpleAssetResponse>(
          uint16_t(200),
          "application/binary",
          HttpHeaders{},
          std::move(data)));
}

std::vector<std::string> currentCreditHtml(CreditSystem& creditSystem) {
  std::vector<std::string> result;
  for (const Credit& credit : creditSystem.getSnapshot().currentCredits) {
    result.emplace_back(creditSystem.getHtml(credit));
  }
  return result;
}

} // namespace

TEST_CASE("IonRasterOverlay") {
  // Serve the TMS test data, and a Cesium ion endpoint response that points
  // at it and carries an attribution.
  std::filesystem::path dataDir(CesiumRasterOverlays_TEST_DATA_DIR);
  std::map<std::string, std::shared_ptr<SimpleAssetRequest>> mapUrlToRequest;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(
           dataDir / "Cesium_Logo_Color")) {
    if (!entry.is_regular_file())
      continue;
    std::string url = "file:///" + StringHelpers::toStringUtf8(
                                       entry.path().generic_u8string());
    mapUrlToRequest[url] = makeRequest(url, readFile(entry.path()));
  }

  const std::string tmr =
      "file:///" + StringHelpers::toStringUtf8(
                       (dataDir / "Cesium_Logo_Color" / "tilemapresource.xml")
                           .generic_u8string());
  const std::string endpointJson = R"({
    "type": "IMAGERY",
    "url": ")" + tmr + R"(",
    "accessToken": "tms-token",
    "attributions": [{ "html": "Ion attribution", "collapsible": false }]
  })";
  const std::string endpointUrl =
      "https://ion.test/v1/assets/1/endpoint?access_token=ion-token";
  mapUrlToRequest[endpointUrl] = makeRequest(
      endpointUrl,
      std::vector<std::byte>(
          reinterpret_cast<const std::byte*>(endpointJson.data()),
          reinterpret_cast<const std::byte*>(
              endpointJson.data() + endpointJson.size())));

  auto pAssetAccessor =
      std::make_shared<SimpleAssetAccessor>(std::move(mapUrlToRequest));
  AsyncSystem asyncSystem{std::make_shared<SimpleTaskProcessor>()};
  auto pCreditSystem = std::make_shared<CreditSystem>();

  IntrusivePointer<IonRasterOverlay> pOverlay =
      new IonRasterOverlay("test", 1, "ion-token", {}, "https://ion.test/");
  IntrusivePointer<ActivatedRasterOverlay> pActivated = pOverlay->activate(
      RasterOverlayExternals{
          .pAssetAccessor = pAssetAccessor,
          .asyncSystem = asyncSystem,
          .pCreditSystem = pCreditSystem,
          .pLogger = spdlog::default_logger()},
      CesiumGeospatial::Ellipsoid::WGS84);
  waitForFuture(asyncSystem, pActivated->getReadyEvent().thenImmediately([]() {
  }));
  RasterOverlayTileProvider* pProvider = pActivated->getTileProvider();
  REQUIRE(pProvider);

  SUBCASE("reports the Cesium ion attributions as credits") {
    CreditReferencer referencer(pCreditSystem);
    pProvider->addCredits(referencer);
    CHECK(
        currentCreditHtml(*pCreditSystem) ==
        std::vector<std::string>{"Ion attribution"});
  }

  SUBCASE("still reports them after loading a tile") {
    IntrusivePointer<RasterOverlayTile> pTile = pActivated->getTile(
        pProvider->getCoverageRectangle(),
        glm::dvec2(256.0, 256.0));
    REQUIRE(pTile);
    waitForFuture(asyncSystem, pActivated->loadTile(*pTile));
    CHECK(pTile->getImage());

    CreditReferencer referencer(pCreditSystem);
    pProvider->addCredits(referencer);
    CHECK(
        currentCreditHtml(*pCreditSystem) ==
        std::vector<std::string>{"Ion attribution"});
  }
}
