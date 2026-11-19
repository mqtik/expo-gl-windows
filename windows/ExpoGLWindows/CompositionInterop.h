#pragma once

#include <unknwn.h>
#include <windows.h>

namespace ExpoGLInterop {

struct __declspec(uuid("FAB19398-6D19-4D8A-B752-8F096C396069")) ICompositorInterop : ::IUnknown {
  virtual HRESULT __stdcall CreateGraphicsDevice(::IUnknown *renderingDevice, void **result) = 0;
};

struct __declspec(uuid("2D6355C2-AD57-4EAE-92E4-4C3EFF65D578")) ICompositionDrawingSurfaceInterop : ::IUnknown {
  virtual HRESULT __stdcall BeginDraw(const RECT *updateRect, REFIID iid, void **updateObject, POINT *updateOffset) = 0;
  virtual HRESULT __stdcall EndDraw() = 0;
  virtual HRESULT __stdcall Resize(SIZE sizePixels) = 0;
  virtual HRESULT __stdcall Scroll(const RECT *scrollRect, const RECT *clipRect, int offsetX, int offsetY) = 0;
  virtual HRESULT __stdcall ResumeDraw() = 0;
  virtual HRESULT __stdcall SuspendDraw() = 0;
};

} // namespace ExpoGLInterop
