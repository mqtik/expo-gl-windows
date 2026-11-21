#include "pch.h"

#include "ExpoGLView.h"

#include <ReactContext.h>
#include <winrt/Microsoft.Graphics.DirectX.h>

#include <cmath>

namespace winrt::ExpoGLWindows {

namespace Composition = winrt::Microsoft::UI::Composition;
namespace ReactNative = winrt::Microsoft::ReactNative;

void RegisterExpoGLView(ReactNative::IReactPackageBuilder const &packageBuilder) noexcept {
  Codegen::RegisterViewManagerAdapter_ExpoGLNativeComponent<ExpoGLView>(packageBuilder, {});
}

ExpoGLView::~ExpoGLView() {
  ReleaseSurface();
}

void ExpoGLView::Initialize(const ReactNative::ComponentView &view) noexcept {
  m_destroyingRevoker = view.Destroying(
      winrt::auto_revoke, [weakThis = get_weak()](const winrt::IInspectable &, const ReactNative::ComponentView &) {
        if (auto strongThis = weakThis.get()) {
          strongThis->ReleaseSurface();
        }
      });
}

Composition::Visual ExpoGLView::CreateVisual(const ReactNative::ComponentView &view) noexcept {
  m_compositor = view.as<ReactNative::Composition::ComponentView>().Compositor();
  m_visual = m_compositor.CreateSpriteVisual();
  return m_visual;
}

void ExpoGLView::UpdateLayoutMetrics(
    const ReactNative::ComponentView &view,
    const ReactNative::LayoutMetrics &newLayoutMetrics,
    const ReactNative::LayoutMetrics &) noexcept {
  auto width = static_cast<uint32_t>(std::lround(newLayoutMetrics.Frame.Width * newLayoutMetrics.PointScaleFactor));
  auto height = static_cast<uint32_t>(std::lround(newLayoutMetrics.Frame.Height * newLayoutMetrics.PointScaleFactor));
  if (width == 0 || height == 0) {
    return;
  }
  if (m_context) {
    m_context->Resize(width, height);
    return;
  }
  try {
    CreateSurface(view, width, height);
  } catch (const std::exception &error) {
    EXGLSysLog("Creating the GLView surface failed: %s", error.what());
  } catch (const winrt::hresult_error &error) {
    EXGLSysLog("Creating the GLView surface failed: %ls", error.message().c_str());
  }
}

void ExpoGLView::CreateSurface(const ReactNative::ComponentView &view, uint32_t width, uint32_t height) {
  auto context = GLContext::CreateForSurface(width, height);

  auto interop = m_compositor.as<ExpoGLInterop::ICompositorInterop>();
  Composition::CompositionGraphicsDevice graphicsDevice{nullptr};
  winrt::check_hresult(interop->CreateGraphicsDevice(context->Device(), winrt::put_abi(graphicsDevice)));
  auto surface = graphicsDevice.CreateDrawingSurface(
      {static_cast<float>(width), static_cast<float>(height)},
      winrt::Microsoft::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
      winrt::Microsoft::Graphics::DirectX::DirectXAlphaMode::Premultiplied);
  context->SetDrawingSurface(surface.as<ExpoGLInterop::ICompositionDrawingSurfaceInterop>());
  auto brush = m_compositor.CreateSurfaceBrush(surface);
  brush.Stretch(Composition::CompositionStretch::Fill);
  brush.Scale({1.0f, -1.0f});
  auto brushCenter = m_compositor.CreateExpressionAnimation(L"visual.Size * 0.5");
  brushCenter.SetReferenceParameter(L"visual", m_visual);
  brush.StartAnimation(L"CenterPoint", brushCenter);
  m_visual.Brush(brush);
  m_graphicsDevice = graphicsDevice;

  m_context = context;
  GLContextRegistry::Add(context);

  std::weak_ptr<GLContext> weakContext = context;
  auto eventEmitter = EventEmitter();
  ReactNative::ReactContext(view.ReactContext()).CallInvoker()->invokeAsync(
      [weakContext, eventEmitter](facebook::jsi::Runtime &runtime) {
        auto context = weakContext.lock();
        if (!context) {
          return;
        }
        try {
          context->Prepare(runtime);
        } catch (const std::exception &error) {
          EXGLSysLog("Preparing the GL context failed: %s", error.what());
          return;
        }
        if (eventEmitter) {
          eventEmitter->onSurfaceCreate({static_cast<int32_t>(context->Id())});
        }
      });
}

void ExpoGLView::ReleaseSurface() noexcept {
  if (!m_context) {
    return;
  }
  auto context = std::move(m_context);
  GLContextRegistry::Remove(context->Id());
  if (m_visual) {
    m_visual.Brush(nullptr);
  }
  context->Destroy();
  m_graphicsDevice = nullptr;
}

} // namespace winrt::ExpoGLWindows
