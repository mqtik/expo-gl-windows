#include <EXGLImageUtils.h>

#include <windows.h>

#include <cstdarg>
#include <cstring>
#include <string>

#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_WINDOWS_UTF8
#define STB_IMAGE_IMPLEMENTATION

#include <stb_image.h>

namespace jsi = facebook::jsi;

void ExglWindowsLog(const char *format, ...) {
  char buffer[1024];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  OutputDebugStringA(buffer);
  OutputDebugStringA("\n");
}

namespace expo {
namespace gl_cpp {

GLuint bytesPerPixel(GLenum type, GLenum format) {
  int bytesPerComponent = 0;
  switch (type) {
    case GL_UNSIGNED_BYTE:
      bytesPerComponent = 1;
      break;
    case GL_FLOAT:
      bytesPerComponent = 4;
      break;
    case GL_HALF_FLOAT:
      bytesPerComponent = 2;
      break;
    case GL_UNSIGNED_SHORT_5_6_5:
    case GL_UNSIGNED_SHORT_4_4_4_4:
    case GL_UNSIGNED_SHORT_5_5_5_1:
      return 2;
  }

  switch (format) {
    case GL_LUMINANCE:
    case GL_ALPHA:
      return 1 * bytesPerComponent;
    case GL_LUMINANCE_ALPHA:
      return 2 * bytesPerComponent;
    case GL_RGB:
      return 3 * bytesPerComponent;
    case GL_RGBA:
      return 4 * bytesPerComponent;
  }
  return 0;
}

void flipPixels(GLubyte *pixels, size_t bytesPerRow, size_t rows) {
  if (!pixels || rows < 2) {
    return;
  }
  std::string scratch(bytesPerRow, '\0');
  for (size_t top = 0, bottom = rows - 1; top < bottom; ++top, --bottom) {
    GLubyte *topRow = pixels + top * bytesPerRow;
    GLubyte *bottomRow = pixels + bottom * bytesPerRow;
    std::memcpy(scratch.data(), topRow, bytesPerRow);
    std::memcpy(topRow, bottomRow, bytesPerRow);
    std::memcpy(bottomRow, scratch.data(), bytesPerRow);
  }
}

static int hexValue(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }
  return -1;
}

static std::string pathFromFileUri(const std::string &uri) {
  std::string path;
  path.reserve(uri.size());
  for (size_t i = 7; i < uri.size(); ++i) {
    if (uri[i] == '%' && i + 2 < uri.size() && hexValue(uri[i + 1]) >= 0 && hexValue(uri[i + 2]) >= 0) {
      path.push_back(static_cast<char>(hexValue(uri[i + 1]) * 16 + hexValue(uri[i + 2])));
      i += 2;
    } else {
      path.push_back(uri[i]);
    }
  }
  bool hasDriveAfterSlash = path.size() >= 3 && path[0] == '/' && path[2] == ':';
  if (hasDriveAfterSlash) {
    path.erase(0, 1);
  }
  return path;
}

std::shared_ptr<uint8_t> loadImage(
  jsi::Runtime &runtime,
  const jsi::Object &jsPixels,
  int *fileWidth,
  int *fileHeight,
  int *fileComp) {
  auto localUriProp = jsPixels.getProperty(runtime, "localUri");
  if (!localUriProp.isString()) {
    return std::shared_ptr<uint8_t>(nullptr);
  }
  auto localUri = localUriProp.asString(runtime).utf8(runtime);
  if (localUri.rfind("file://", 0) != 0) {
    throw std::runtime_error("EXGL: Only local file URLs are supported");
  }
  auto path = pathFromFileUri(localUri);
  return std::shared_ptr<uint8_t>(
    stbi_load(path.c_str(), fileWidth, fileHeight, fileComp, STBI_rgb_alpha),
    [](void *data) { stbi_image_free(data); });
}

} // namespace gl_cpp
} // namespace expo
