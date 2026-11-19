#pragma once

#include "pch.h"

#include "NativeModules.h"

namespace winrt::ExpoGLWindows {

REACT_MODULE(ExpoGLModule, L"ExpoGL")
struct ExpoGLModule {
  REACT_INIT(Initialize)
  void Initialize(React::ReactContext const &reactContext) noexcept;

  REACT_METHOD(createContextAsync)
  void createContextAsync(React::ReactPromise<React::JSValueObject> promise) noexcept;

  REACT_METHOD(destroyContextAsync)
  void destroyContextAsync(double exglCtxId, React::ReactPromise<bool> promise) noexcept;

  REACT_METHOD(takeSnapshotAsync)
  void takeSnapshotAsync(
      double exglCtxId,
      React::JSValueObject options,
      React::ReactPromise<React::JSValueObject> promise) noexcept;

 private:
  React::ReactContext m_context;
};

} // namespace winrt::ExpoGLWindows
