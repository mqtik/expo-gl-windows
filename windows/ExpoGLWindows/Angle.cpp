#include "pch.h"

#include "Angle.h"

#include <stdexcept>

namespace winrt::ExpoGLWindows {

constexpr wchar_t AngleLibrary[] = L"av_libglesv2.dll";

template <typename T>
static void Resolve(HMODULE module, T &target, const char *name) {
  target = reinterpret_cast<T>(GetProcAddress(module, name));
  if (!target) {
    throw std::runtime_error(std::string("ANGLE is missing ") + name);
  }
}

static Egl LoadFrom(HMODULE module) {
  Egl egl{};
  Resolve(module, egl.GetPlatformDisplayEXT, "EGL_GetPlatformDisplayEXT");
  Resolve(module, egl.CreateDeviceANGLE, "EGL_CreateDeviceANGLE");
  Resolve(module, egl.ReleaseDeviceANGLE, "EGL_ReleaseDeviceANGLE");
  Resolve(module, egl.Initialize, "EGL_Initialize");
  Resolve(module, egl.Terminate, "EGL_Terminate");
  Resolve(module, egl.GetError, "EGL_GetError");
  Resolve(module, egl.QueryString, "EGL_QueryString");
  Resolve(module, egl.ChooseConfig, "EGL_ChooseConfig");
  Resolve(module, egl.BindAPI, "EGL_BindAPI");
  Resolve(module, egl.CreateContext, "EGL_CreateContext");
  Resolve(module, egl.DestroyContext, "EGL_DestroyContext");
  Resolve(module, egl.CreatePbufferSurface, "EGL_CreatePbufferSurface");
  Resolve(module, egl.CreatePbufferFromClientBuffer, "EGL_CreatePbufferFromClientBuffer");
  Resolve(module, egl.DestroySurface, "EGL_DestroySurface");
  Resolve(module, egl.MakeCurrent, "EGL_MakeCurrent");
  Resolve(module, egl.ReleaseThread, "EGL_ReleaseThread");
  return egl;
}

const Egl &LoadEgl() {
  static const Egl egl = [] {
    HMODULE module = LoadLibraryW(AngleLibrary);
    if (!module) {
      throw std::runtime_error("av_libglesv2.dll (ANGLE) was not found next to the app");
    }
    return LoadFrom(module);
  }();
  return egl;
}

} // namespace winrt::ExpoGLWindows
