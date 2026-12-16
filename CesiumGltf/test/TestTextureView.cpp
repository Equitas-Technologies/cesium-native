#include <CesiumGltf/Sampler.h>
#include <CesiumGltf/TextureView.h>
#include <CesiumImage/ImageAsset.h>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace CesiumGltf;
using namespace CesiumImage;

namespace {

// A 2x1 RGBA image whose left pixel is (1, 2, 3, 4) and right pixel is
// (5, 6, 7, 8).
ImageAsset makeImage() {
  ImageAsset image;
  image.width = 2;
  image.height = 1;
  image.channels = 4;
  image.bytesPerChannel = 1;
  for (uint8_t value = 1; value <= 8; ++value) {
    image.pixelData.push_back(std::byte(value));
  }
  return image;
}

Sampler makeSampler() {
  Sampler sampler;
  sampler.wrapS = Sampler::WrapS::CLAMP_TO_EDGE;
  sampler.wrapT = Sampler::WrapT::CLAMP_TO_EDGE;
  return sampler;
}

} // namespace

TEST_CASE("TextureView::sampleNearestPixel") {
  const Sampler sampler = makeSampler();
  const ImageAsset image = makeImage();
  const TextureView view(sampler, image, 0, nullptr);
  REQUIRE(view.getTextureViewStatus() == TextureViewStatus::Valid);

  const std::vector<int64_t> channels{2, 0, 3};

  SUBCASE("the vector overload returns the requested channels in order") {
    CHECK(
        view.sampleNearestPixel(0.25, 0.5, channels) ==
        std::vector<uint8_t>{3, 1, 4});
    CHECK(
        view.sampleNearestPixel(0.75, 0.5, channels) ==
        std::vector<uint8_t>{7, 5, 8});
  }

  SUBCASE("the buffer overload writes the same bytes and nothing more") {
    std::array<uint8_t, 4> result{0xff, 0xff, 0xff, 0xff};
    view.sampleNearestPixel(0.75, 0.5, channels, result);
    CHECK(result == std::array<uint8_t, 4>{7, 5, 8, 0xff});
  }
}

TEST_CASE("TextureView keeps its own copy of an image it is given") {
  const Sampler sampler = makeSampler();
  ImageAsset image = makeImage();
  const std::vector<int64_t> channels{0};

  for (const bool makeImageCopy : {false, true}) {
    CAPTURE(makeImageCopy);
    TextureViewOptions options;
    options.makeImageCopy = makeImageCopy;
    const TextureView view(sampler, image, 0, nullptr, options);
    REQUIRE(view.getTextureViewStatus() == TextureViewStatus::Valid);
    REQUIRE(view.getImage() != nullptr);
    CHECK(view.getImage() != &image);

    // Changing the caller's image afterwards does not affect the view.
    image.pixelData[0] = std::byte(42);
    CHECK(
        view.sampleNearestPixel(0.25, 0.5, channels) ==
        std::vector<uint8_t>{1});
    image.pixelData[0] = std::byte(1);
  }
}
