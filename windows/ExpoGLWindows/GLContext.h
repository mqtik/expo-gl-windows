#pragma once

#include <EXGLNativeApi.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <d3d11.h>
#include <winrt/base.h>

#include "CompositionInterop.h"

#include <jsi/jsi.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace winrt::ExpoGLWindows {

struct SnapshotOptions {
  std::optional<EXGLObjectId> framebuffer;
  std::optional<int32_t> x;
  std::optional<int32_t> y;
  std::optional<int32_t> width;
  std::optional<int32_t> height;
  bool flip = false;
  std::string format = "jpeg";
  double compress = 1.0;
};

struct Snapshot {
  std::string uri;
  int32_t width = 0;
  int32_t height = 0;
};

class GLContext {
 public:
  static std::shared_ptr<GLContext> CreateForSurface(uint32_t width, uint32_t height);
  static std::shared_ptr<GLContext> CreateHeadless();

  ~GLContext();

  EXGLContextId Id() const noexcept {
    return m_id;
  }

  ID3D11Device *Device() const noexcept {
    return m_device.get();
  }

  void SetDrawingSurface(winrt::com_ptr<ExpoGLInterop::ICompositionDrawingSurfaceInterop> surface);

  void Prepare(facebook::jsi::Runtime &runtime);
  void Resize(uint32_t width, uint32_t height);
  bool TakeSnapshot(SnapshotOptions options, std::function<void(std::optional<Snapshot>, std::string)> done);
  void Destroy();

 private:
  GLContext(uint32_t width, uint32_t height, bool presents);

  bool Post(std::function<void()> work);
  void RunLoop();
  void RequestFlush();
  void Flush();
  void InitializeEgl();
  void CreateDrawingSurface();
  void ReleaseDrawingSurface();
  void ResizeOnGLThread(uint32_t width, uint32_t height);
  void Present();
  void TeardownEgl();
  Snapshot ReadSnapshot(const SnapshotOptions &options);

  EXGLContextId m_id;
  bool m_presents;
  uint32_t m_width;
  uint32_t m_height;

  winrt::com_ptr<ID3D11Device> m_device;
  winrt::com_ptr<ID3D11DeviceContext> m_deviceContext;
  winrt::com_ptr<ExpoGLInterop::ICompositionDrawingSurfaceInterop> m_drawingSurface;
  winrt::com_ptr<ID3D11Texture2D> m_drawingTexture;

  EGLDeviceEXT m_eglDevice = nullptr;
  EGLDisplay m_display = EGL_NO_DISPLAY;
  EGLConfig m_config = nullptr;
  EGLContext m_context = EGL_NO_CONTEXT;
  EGLSurface m_surface = EGL_NO_SURFACE;

  std::promise<std::string> m_initialized;
  std::shared_future<std::string> m_initializedResult;

  std::mutex m_queueMutex;
  std::condition_variable m_queueChanged;
  std::deque<std::function<void()>> m_queue;
  bool m_stopping = false;
  std::atomic_bool m_flushPending = false;
  std::atomic_bool m_destroyed = false;
  std::thread m_thread;
};

class GLContextRegistry {
 public:
  static void Add(std::shared_ptr<GLContext> context);
  static std::shared_ptr<GLContext> Find(EXGLContextId id);
  static std::shared_ptr<GLContext> Remove(EXGLContextId id);
};

std::string EncodeSnapshot(const uint8_t *topDownRgba, int32_t width, int32_t height, const SnapshotOptions &options);

} // namespace winrt::ExpoGLWindows
