#include "pch.h"

#include "ExpoGLModule.h"

#include "GLContext.h"

#include <ReactContext.h>

namespace winrt::ExpoGLWindows {

static std::optional<double> NumberField(const React::JSValueObject &object, const char *name) {
  auto found = object.find(name);
  if (found == object.end() || found->second.Type() != React::JSValueType::Double &&
          found->second.Type() != React::JSValueType::Int64) {
    return std::nullopt;
  }
  return found->second.AsDouble();
}

static SnapshotOptions ReadSnapshotOptions(const React::JSValueObject &object) {
  SnapshotOptions options;
  auto framebuffer = object.find("framebuffer");
  if (framebuffer != object.end() && framebuffer->second.Type() == React::JSValueType::Object) {
    if (auto id = NumberField(framebuffer->second.AsObject(), "id")) {
      options.framebuffer = static_cast<EXGLObjectId>(*id);
    }
  }
  auto rect = object.find("rect");
  if (rect != object.end() && rect->second.Type() == React::JSValueType::Object) {
    const auto &rectObject = rect->second.AsObject();
    auto toInt = [](std::optional<double> value) -> std::optional<int32_t> {
      return value ? std::optional<int32_t>(static_cast<int32_t>(*value)) : std::nullopt;
    };
    options.x = toInt(NumberField(rectObject, "x"));
    options.y = toInt(NumberField(rectObject, "y"));
    options.width = toInt(NumberField(rectObject, "width"));
    options.height = toInt(NumberField(rectObject, "height"));
  }
  auto flip = object.find("flip");
  if (flip != object.end() && flip->second.Type() == React::JSValueType::Boolean) {
    options.flip = flip->second.AsBoolean();
  }
  auto format = object.find("format");
  if (format != object.end() && format->second.Type() == React::JSValueType::String) {
    options.format = format->second.AsString();
  }
  if (auto compress = NumberField(object, "compress")) {
    options.compress = *compress;
  }
  return options;
}

void ExpoGLModule::Initialize(React::ReactContext const &reactContext) noexcept {
  m_context = reactContext;
  m_context.CallInvoker()->invokeAsync([](facebook::jsi::Runtime &runtime) {
    EXGLInstallWebGLBindings(&runtime);
  });
}

void ExpoGLModule::createContextAsync(React::ReactPromise<React::JSValueObject> promise) noexcept {
  std::shared_ptr<GLContext> context;
  try {
    context = GLContext::CreateHeadless();
  } catch (const std::exception &error) {
    promise.Reject(error.what());
    return;
  }
  GLContextRegistry::Add(context);
  m_context.CallInvoker()->invokeAsync([context, promise](facebook::jsi::Runtime &runtime) {
    try {
      context->Prepare(runtime);
      promise.Resolve(React::JSValueObject{{"exglCtxId", static_cast<double>(context->Id())}});
    } catch (const std::exception &error) {
      GLContextRegistry::Remove(context->Id());
      context->Destroy();
      promise.Reject(error.what());
    }
  });
}

void ExpoGLModule::destroyContextAsync(double exglCtxId, React::ReactPromise<bool> promise) noexcept {
  auto context = GLContextRegistry::Remove(static_cast<EXGLContextId>(exglCtxId));
  if (!context) {
    promise.Resolve(false);
    return;
  }
  context->Destroy();
  promise.Resolve(true);
}

void ExpoGLModule::takeSnapshotAsync(
    double exglCtxId,
    React::JSValueObject options,
    React::ReactPromise<React::JSValueObject> promise) noexcept {
  auto context = GLContextRegistry::Find(static_cast<EXGLContextId>(exglCtxId));
  if (!context) {
    promise.Reject("GLContext not found for given context id");
    return;
  }
  bool queued = context->TakeSnapshot(
      ReadSnapshotOptions(options), [promise](std::optional<Snapshot> snapshot, std::string error) {
        if (!snapshot) {
          promise.Reject(error.c_str());
          return;
        }
        promise.Resolve(React::JSValueObject{
            {"uri", snapshot->uri},
            {"localUri", snapshot->uri},
            {"width", static_cast<double>(snapshot->width)},
            {"height", static_cast<double>(snapshot->height)}});
      });
  if (!queued) {
    promise.Reject("GLContext is being destroyed");
  }
}

} // namespace winrt::ExpoGLWindows
