#include <CesiumGeospatial/WebMercatorProjection.h>
#include <CesiumUtility/Math.h>

#include <doctest/doctest.h>

using namespace CesiumGeospatial;
using namespace CesiumUtility;

// The constants are compile-time values, so other translation units can use
// them during their own static initialization.
static_assert(
    WebMercatorProjection::MAXIMUM_GLOBE_RECTANGLE.getNorth() ==
    WebMercatorProjection::MAXIMUM_LATITUDE);
static_assert(
    WebMercatorProjection::MAXIMUM_GLOBE_RECTANGLE.getSouth() ==
    -WebMercatorProjection::MAXIMUM_LATITUDE);
static_assert(
    WebMercatorProjection::MAXIMUM_GLOBE_RECTANGLE.getWest() == -Math::OnePi);
static_assert(
    WebMercatorProjection::MAXIMUM_GLOBE_RECTANGLE.getEast() == Math::OnePi);

TEST_CASE("WebMercatorProjection::MAXIMUM_LATITUDE") {
  // The literal must match the formula it documents. exp and atan may differ
  // in the last bit between C libraries, so compare with a tight tolerance.
  CHECK(Math::equalsEpsilon(
      WebMercatorProjection::MAXIMUM_LATITUDE,
      WebMercatorProjection::mercatorAngleToGeodeticLatitude(Math::OnePi),
      Math::Epsilon15));
  CHECK(Math::equalsEpsilon(
      Math::radiansToDegrees(WebMercatorProjection::MAXIMUM_LATITUDE),
      85.0511287798066,
      Math::Epsilon12));
}
