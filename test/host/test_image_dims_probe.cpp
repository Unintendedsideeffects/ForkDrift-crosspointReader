#include <cstdint>
#include <vector>

#include "Epub/converters/ImageDimsProbe.h"
#include "doctest/doctest.h"

namespace {

std::vector<uint8_t> jpegWithAppnThenSof(const uint16_t width, const uint16_t height, const size_t appnPayload) {
  std::vector<uint8_t> out;
  out.reserve(10 + appnPayload + 8);
  out.push_back(0xFF);
  out.push_back(0xD8);
  out.push_back(0xFF);
  out.push_back(0xE1);
  const uint16_t segLen = static_cast<uint16_t>(2 + appnPayload);
  out.push_back(static_cast<uint8_t>(segLen >> 8));
  out.push_back(static_cast<uint8_t>(segLen));
  out.insert(out.end(), appnPayload, 0x00);
  if (appnPayload >= 6) {
    out[6] = 'E';
    out[7] = 'x';
    out[8] = 'i';
    out[9] = 'f';
    out[10] = 0x00;
    out[11] = 0x00;
  }
  out.push_back(0xFF);
  out.push_back(0xC0);
  out.push_back(0x00);
  out.push_back(0x0B);
  out.push_back(0x08);
  out.push_back(static_cast<uint8_t>(height >> 8));
  out.push_back(static_cast<uint8_t>(height));
  out.push_back(static_cast<uint8_t>(width >> 8));
  out.push_back(static_cast<uint8_t>(width));
  return out;
}

std::vector<uint8_t> pngIhdr(const uint32_t width, const uint32_t height) {
  std::vector<uint8_t> out;
  out.reserve(24);
  const uint8_t sig[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
  out.insert(out.end(), sig, sig + 8);
  out.insert(out.end(), {0x00, 0x00, 0x00, 0x0D, 'I', 'H', 'D', 'R'});
  out.push_back(static_cast<uint8_t>(width >> 24));
  out.push_back(static_cast<uint8_t>(width >> 16));
  out.push_back(static_cast<uint8_t>(width >> 8));
  out.push_back(static_cast<uint8_t>(width));
  out.push_back(static_cast<uint8_t>(height >> 24));
  out.push_back(static_cast<uint8_t>(height >> 16));
  out.push_back(static_cast<uint8_t>(height >> 8));
  out.push_back(static_cast<uint8_t>(height));
  return out;
}

}  // namespace

TEST_CASE("ImageDimsProbe reads JPEG dimensions after an EXIF APPn skip") {
  const auto jpeg = jpegWithAppnThenSof(640, 480, 256);
  ImageDimsProbe probe;
  const size_t written = probe.write(jpeg.data(), jpeg.size());
  CHECK(written < jpeg.size());

  ImageDimensions dims{};
  REQUIRE(probe.getDimensions(dims));
  CHECK(dims.width == 640);
  CHECK(dims.height == 480);
}

TEST_CASE("ImageDimsProbe reads PNG IHDR dimensions") {
  const auto png = pngIhdr(800, 600);
  ImageDimsProbe probe;
  const size_t written = probe.write(png.data(), png.size());
  CHECK(written < png.size());

  ImageDimensions dims{};
  REQUIRE(probe.getDimensions(dims));
  CHECK(dims.width == 800);
  CHECK(dims.height == 600);
}

TEST_CASE("ImageDimsProbe a truncated stream yields no dimensions") {
  const uint8_t truncatedJpeg[] = {0xFF, 0xD8, 0xFF, 0xE1, 0x01, 0x00, 0x45, 0x78};
  ImageDimsProbe probe;
  CHECK(probe.write(truncatedJpeg, sizeof(truncatedJpeg)) == sizeof(truncatedJpeg));

  ImageDimensions dims{};
  CHECK_FALSE(probe.getDimensions(dims));

  const uint8_t truncatedPng[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A};
  ImageDimsProbe pngProbe;
  CHECK(pngProbe.write(truncatedPng, sizeof(truncatedPng)) == sizeof(truncatedPng));
  CHECK_FALSE(pngProbe.getDimensions(dims));
}

TEST_CASE("ImageDimsProbe rejects a non-image byte stream") {
  const uint8_t garbage[] = {'h', 'e', 'l', 'l', 'o', 0x00, 0x01, 0x02};
  ImageDimsProbe probe;
  CHECK(probe.write(garbage, sizeof(garbage)) == 0);

  ImageDimensions dims{};
  CHECK_FALSE(probe.getDimensions(dims));
}

TEST_CASE("ImageDimsProbe write returns short once parsing is finished") {
  const auto jpeg = jpegWithAppnThenSof(100, 50, 64);
  ImageDimsProbe probe;
  const size_t first = probe.write(jpeg.data(), jpeg.size());
  CHECK(first < jpeg.size());

  ImageDimensions dims{};
  REQUIRE(probe.getDimensions(dims));

  const uint8_t extra[] = {0xFF, 0xD9};
  CHECK(probe.write(extra, sizeof(extra)) == 0);
  CHECK(probe.write(static_cast<uint8_t>(0x00)) == 0);
}
