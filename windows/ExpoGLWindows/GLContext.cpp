#include "pch.h"

#include "GLContext.h"

#include "Angle.h"

#include <GLES3/gl3.h>
#include <d3d11_4.h>

#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace winrt::ExpoGLWindows {

constexpr DXGI_FORMAT SurfaceFormat = DXGI_FORMAT_B8G8R8A8_UNORM;

static winrt::com_ptr<ID3D11Device> CreateDevice(D3D_DRIVER_TYPE driverType) {
  constexpr D3D_FEATURE_LEVEL levels[] = {
      D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
  winrt::com_ptr<ID3D11Device> device;
  HRESULT hr = D3D11CreateDevice(
      nullptr,
      driverType,
      nullptr,
      D3D11_CREATE_DEVICE_BGRA_SUPPORT,
      levels,
      ARRAYSIZE(levels),
      D3D11_SDK_VERSION,
      device.put(),
      nullptr,
      nullptr);
  return SUCCEEDED(hr) ? device : nullptr;
}

static winrt::com_ptr<ID3D11Device> CreateSharedDevice() {
  auto device = CreateDevice(D3D_DRIVER_TYPE_HARDWARE);
  if (!device) {
    device = CreateDevice(D3D_DRIVER_TYPE_WARP);
  }
  if (!device) {
    throw std::runtime_error("Direct3D 11 is not available");
  }
  if (auto multithread = device.try_as<ID3D11Multithread>()) {
    multithread->SetMultithreadProtected(TRUE);
  }
  return device;
}

std::shared_ptr<GLContext> GLContext::CreateForSurface(uint32_t width, uint32_t height) {
  return std::shared_ptr<GLContext>(new GLContext(width, height, true));
}

std::shared_ptr<GLContext> GLContext::CreateHeadless() {
  return std::shared_ptr<GLContext>(new GLContext(1, 1, false));
}

GLContext::GLContext(uint32_t width, uint32_t height, bool presents)
    : m_id(EXGLContextCreate()), m_presents(presents), m_width(width), m_height(height) {
  m_initializedResult = m_initialized.get_future().share();
  m_device = CreateSharedDevice();
  m_device->GetImmediateContext(m_deviceContext.put());
  m_thread = std::thread([this] { RunLoop(); });
  Post([this] { InitializeEgl(); });
}

GLContext::~GLContext() {
  Destroy();
}

bool GLContext::Post(std::function<void()> work) {
  {
    std::lock_guard lock(m_queueMutex);
    if (m_stopping) {
      return false;
    }
    m_queue.push_back(std::move(work));
  }
  m_queueChanged.notify_one();
  return true;
}

void GLContext::RunLoop() {
  while (true) {
    std::function<void()> work;
    {
      std::unique_lock lock(m_queueMutex);
      m_queueChanged.wait(lock, [this] { return m_stopping || !m_queue.empty(); });
      if (m_queue.empty()) {
        break;
      }
      work = std::move(m_queue.front());
      m_queue.pop_front();
    }
    work();
  }
  LoadEgl().ReleaseThread();
}

void GLContext::InitializeEgl() {
  try {
    const auto &egl = LoadEgl();
    m_eglDevice = egl.CreateDeviceANGLE(EGL_D3D11_DEVICE_ANGLE, m_device.get(), nullptr);
    if (!m_eglDevice) {
      throw std::runtime_error("eglCreateDeviceANGLE failed");
    }
    m_display = egl.GetPlatformDisplayEXT(EGL_PLATFORM_DEVICE_EXT, m_eglDevice, nullptr);
    if (m_display == EGL_NO_DISPLAY || !egl.Initialize(m_display, nullptr, nullptr)) {
      throw std::runtime_error("eglInitialize failed");
    }
    egl.BindAPI(EGL_OPENGL_ES_API);

    int clientVersion = 3;
    for (EGLint renderable : {EGL_OPENGL_ES3_BIT, EGL_OPENGL_ES2_BIT}) {
      const EGLint configAttributes[] = {
          EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
          EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8,
          EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
          EGL_RENDERABLE_TYPE, renderable,
          EGL_NONE};
      EGLint count = 0;
      if (egl.ChooseConfig(m_display, configAttributes, &m_config, 1, &count) && count > 0) {
        break;
      }
      m_config = nullptr;
      clientVersion = 2;
    }
    if (!m_config) {
      throw std::runtime_error("No EGL config with RGBA8, depth 24 and stencil 8");
    }

    const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, clientVersion, EGL_NONE};
    m_context = egl.CreateContext(m_display, m_config, EGL_NO_CONTEXT, contextAttributes);
    if (m_context == EGL_NO_CONTEXT) {
      throw std::runtime_error("eglCreateContext failed");
    }
    CreateDrawingSurface();
    m_initialized.set_value({});
  } catch (const std::exception &error) {
    m_initialized.set_value(error.what());
  }
}

void GLContext::CreateDrawingSurface() {
  const auto &egl = LoadEgl();
  if (m_presents) {
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = m_width;
    desc.Height = m_height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = SurfaceFormat;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    winrt::check_hresult(m_device->CreateTexture2D(&desc, nullptr, m_drawingTexture.put()));
    const EGLint attributes[] = {EGL_WIDTH, static_cast<EGLint>(m_width), EGL_HEIGHT, static_cast<EGLint>(m_height), EGL_NONE};
    m_surface = egl.CreatePbufferFromClientBuffer(
        m_display, EGL_D3D_TEXTURE_ANGLE, static_cast<EGLClientBuffer>(m_drawingTexture.get()), m_config, attributes);
  } else {
    const EGLint attributes[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    m_surface = egl.CreatePbufferSurface(m_display, m_config, attributes);
  }
  if (m_surface == EGL_NO_SURFACE) {
    throw std::runtime_error("Creating the EGL drawing surface failed");
  }
  if (!egl.MakeCurrent(m_display, m_surface, m_surface, m_context)) {
    throw std::runtime_error("eglMakeCurrent failed");
  }
}

void GLContext::ReleaseDrawingSurface() {
  const auto &egl = LoadEgl();
  egl.MakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, m_context);
  if (m_surface != EGL_NO_SURFACE) {
    egl.DestroySurface(m_display, m_surface);
    m_surface = EGL_NO_SURFACE;
  }
  m_drawingTexture = nullptr;
}

void GLContext::Prepare(facebook::jsi::Runtime &runtime) {
  auto error = m_initializedResult.get();
  if (!error.empty()) {
    throw std::runtime_error(error);
  }
  EXGLContextPrepare(&runtime, m_id, [this] { RequestFlush(); });
}

void GLContext::RequestFlush() {
  if (!m_flushPending.exchange(true)) {
    Post([this] { Flush(); });
  }
}

void GLContext::Flush() {
  m_flushPending = false;
  EXGLContextFlush(m_id);
  if (EXGLContextNeedsRedraw(m_id)) {
    Present();
    EXGLContextDrawEnded(m_id);
  }
}

void GLContext::SetDrawingSurface(winrt::com_ptr<ExpoGLInterop::ICompositionDrawingSurfaceInterop> surface) {
  Post([this, surface = std::move(surface)]() mutable { m_drawingSurface = std::move(surface); });
}

void GLContext::Present() {
  if (!m_drawingSurface || !m_drawingTexture) {
    return;
  }
  glFlush();
  winrt::com_ptr<ID3D11Texture2D> target;
  POINT offset{};
  if (FAILED(m_drawingSurface->BeginDraw(nullptr, __uuidof(ID3D11Texture2D), target.put_void(), &offset))) {
    return;
  }
  m_deviceContext->CopySubresourceRegion(target.get(), 0, offset.x, offset.y, 0, m_drawingTexture.get(), 0, nullptr);
  m_drawingSurface->EndDraw();
}

void GLContext::Resize(uint32_t width, uint32_t height) {
  Post([this, width, height] { ResizeOnGLThread(width, height); });
}

void GLContext::ResizeOnGLThread(uint32_t width, uint32_t height) {
  if (!m_presents || width == 0 || height == 0 || (width == m_width && height == m_height) ||
      m_context == EGL_NO_CONTEXT) {
    return;
  }
  ReleaseDrawingSurface();
  m_width = width;
  m_height = height;
  if (m_drawingSurface) {
    m_drawingSurface->Resize({static_cast<LONG>(m_width), static_cast<LONG>(m_height)});
  }
  try {
    CreateDrawingSurface();
  } catch (const std::exception &error) {
    EXGLSysLog("Resizing the GLView surface failed: %s", error.what());
  }
}

bool GLContext::TakeSnapshot(
    SnapshotOptions options,
    std::function<void(std::optional<Snapshot>, std::string)> done) {
  return Post([this, options = std::move(options), done = std::move(done)] {
    try {
      EXGLContextFlush(m_id);
      done(ReadSnapshot(options), {});
    } catch (const std::exception &error) {
      done(std::nullopt, error.what());
    }
  });
}

Snapshot GLContext::ReadSnapshot(const SnapshotOptions &options) {
  GLint previousFramebuffer = 0;
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFramebuffer);
  GLuint framebuffer = options.framebuffer ? EXGLContextGetObject(m_id, *options.framebuffer) : 0;
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

  GLint viewport[4] = {};
  glGetIntegerv(GL_VIEWPORT, viewport);
  GLint x = options.x.value_or(0);
  GLint y = options.y.value_or(0);
  GLint width = options.width.value_or(framebuffer ? viewport[2] : static_cast<GLint>(m_width));
  GLint height = options.height.value_or(framebuffer ? viewport[3] : static_cast<GLint>(m_height));
  if (width <= 0 || height <= 0) {
    glBindFramebuffer(GL_FRAMEBUFFER, previousFramebuffer);
    throw std::runtime_error("Snapshot size must be positive");
  }

  std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  glBindFramebuffer(GL_FRAMEBUFFER, previousFramebuffer);

  size_t rowBytes = static_cast<size_t>(width) * 4;
  std::vector<uint8_t> topDown(pixels.size());
  for (GLint row = 0; row < height; ++row) {
    GLint sourceRow = options.flip ? row : height - 1 - row;
    std::memcpy(topDown.data() + row * rowBytes, pixels.data() + sourceRow * rowBytes, rowBytes);
  }

  Snapshot snapshot;
  snapshot.uri = EncodeSnapshot(topDown.data(), width, height, options);
  snapshot.width = width;
  snapshot.height = height;
  return snapshot;
}

void GLContext::TeardownEgl() {
  const auto &egl = LoadEgl();
  if (m_display != EGL_NO_DISPLAY) {
    ReleaseDrawingSurface();
    egl.MakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (m_context != EGL_NO_CONTEXT) {
      egl.DestroyContext(m_display, m_context);
      m_context = EGL_NO_CONTEXT;
    }
    egl.Terminate(m_display);
    m_display = EGL_NO_DISPLAY;
  }
  if (m_eglDevice) {
    egl.ReleaseDeviceANGLE(m_eglDevice);
    m_eglDevice = nullptr;
  }
}

void GLContext::Destroy() {
  if (m_destroyed.exchange(true)) {
    return;
  }
  EXGLContextDestroy(m_id);
  Post([this] {
    try {
      TeardownEgl();
    } catch (const std::exception &error) {
      EXGLSysLog("Destroying the GL context failed: %s", error.what());
    }
  });
  {
    std::lock_guard lock(m_queueMutex);
    m_stopping = true;
  }
  m_queueChanged.notify_one();
  if (m_thread.joinable()) {
    m_thread.join();
  }
  m_drawingSurface = nullptr;
  m_deviceContext = nullptr;
  m_device = nullptr;
}

static std::mutex &RegistryMutex() {
  static std::mutex mutex;
  return mutex;
}

static std::unordered_map<EXGLContextId, std::shared_ptr<GLContext>> &Registry() {
  static std::unordered_map<EXGLContextId, std::shared_ptr<GLContext>> registry;
  return registry;
}

void GLContextRegistry::Add(std::shared_ptr<GLContext> context) {
  std::lock_guard lock(RegistryMutex());
  Registry()[context->Id()] = std::move(context);
}

std::shared_ptr<GLContext> GLContextRegistry::Find(EXGLContextId id) {
  std::lock_guard lock(RegistryMutex());
  auto found = Registry().find(id);
  return found == Registry().end() ? nullptr : found->second;
}

std::shared_ptr<GLContext> GLContextRegistry::Remove(EXGLContextId id) {
  std::lock_guard lock(RegistryMutex());
  auto found = Registry().find(id);
  if (found == Registry().end()) {
    return nullptr;
  }
  auto context = std::move(found->second);
  Registry().erase(found);
  return context;
}

} // namespace winrt::ExpoGLWindows
