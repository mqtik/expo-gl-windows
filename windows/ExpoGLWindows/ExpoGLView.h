#pragma once

#include "pch.h"

#include "codegen/react/components/ExpoGLWindowsSpec/ViewManagerAdapter_ExpoGL.g.h"

#include "GLContext.h"

#include <winrt/Microsoft.ReactNative.Composition.h>
#include <winrt/Microsoft.UI.Composition.h>

namespace winrt::ExpoGLWindows {

void RegisterExpoGLView(winrt::Microsoft::ReactNative::IReactPackageBuilder const &packageBuilder) noexcept;

struct ExpoGLView : winrt::implements<ExpoGLView, winrt::IInspectable>,
                    Codegen::BaseViewManagerAdapter_ExpoGL<ExpoGLView> {
  ~ExpoGLView();

  void Initialize(const winrt::Microsoft::ReactNative::ComponentView &view) noexcept override;

  winrt::Microsoft::UI::Composition::Visual CreateVisual(
      const winrt::Microsoft::ReactNative::ComponentView &view) noexcept override;

  void UpdateLayoutMetrics(
      const winrt::Microsoft::ReactNative::ComponentView &view,
      const winrt::Microsoft::ReactNative::LayoutMetrics &newLayoutMetrics,
      const winrt::Microsoft::ReactNative::LayoutMetrics &oldLayoutMetrics) noexcept override;

 private:
  void CreateSurface(const winrt::Microsoft::ReactNative::ComponentView &view, uint32_t width, uint32_t height);
  void ReleaseSurface() noexcept;

  winrt::Microsoft::UI::Composition::Compositor m_compositor{nullptr};
  winrt::Microsoft::UI::Composition::SpriteVisual m_visual{nullptr};
  winrt::Microsoft::UI::Composition::CompositionGraphicsDevice m_graphicsDevice{nullptr};
  std::shared_ptr<GLContext> m_context;
  winrt::Microsoft::ReactNative::ComponentView::Destroying_revoker m_destroyingRevoker;
};

} // namespace winrt::ExpoGLWindows
