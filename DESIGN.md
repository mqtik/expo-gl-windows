# expo-gl-windows: design

`expo-gl-windows` makes the unmodified `expo-gl` package work on React Native Windows (RNW). An
app keeps `import { GLView } from 'expo-gl'`, gets an `ExpoWebGLRenderingContext` in
`onContextCreate`, and renders three.js exactly as on Android and iOS. The library adds a Windows
native module (C++/WinRT, New Architecture) and a small JS shim. It renders OpenGL ES through ANGLE
on Direct3D 11 and presents into the Fabric composition tree.

Status: Phase 1 (research and design). No native code yet; it waits for approval.

## 1. Versions

| Piece | Pin | Why |
| --- | --- | --- |
| react-native-windows | **0.85.2** (`latest`, 2026-11-13) | Newest release. Its peer is `react-native ^0.85.0`. |
| react-native | **0.85.x** | Matches RNW 0.85. |
| Expo SDK on the same app (Android/iOS side) | **SDK 56** (`expo@56`, bundles RN 0.85.3) | The only SDK on RN 0.85. SDK 57 is RN 0.86 and SDK 58 is RN 0.88, which RNW doesn't support yet. |
| expo-gl | **~56.0.6** (SDK 56) | The C++ core and JS that this library compiles and resolves against. Main (58.x) has the same core and C API. |
| Hermes, Fabric, TurboModules | RNW 0.85 defaults | New Architecture only. The old architecture (Paper/UWP) is out of scope. |
| ANGLE | prebuilt D3D11 build, see §5 | |

The library follows RNW: when a new RNW line ships, the pins move to it and to the Expo SDK on the
same RN minor.

## 2. How expo-gl works today

Source: `github.com/expo/expo/packages/expo-gl` (read at `main` 7562583 and at npm `56.0.6`).

### JS (`src/GLView.tsx`)

- It imports `requireNativeModule`, `requireNativeViewManager`/`requireNativeView`,
  `UnavailabilityError` and `CodedError` from `expo-modules-core` (56.x) or `expo` (58.x). These are
  the only Expo imports. `GLWorkletContextManager` loads `react-native-reanimated` only inside a
  `try`.
- `requireNativeModule('ExpoGL')` provides `createContextAsync() → {exglCtxId}`,
  `destroyContextAsync(id) → bool`, `takeSnapshotAsync(id, options) → GLSnapshot`, and optionally
  `createCameraTextureAsync` and `destroyObjectAsync` (JS checks for them and throws
  `UnavailabilityError` when they are missing).
- `requireNativeView('ExpoGL')` is the host component. Props: `onSurfaceCreate` (direct event,
  payload `{exglCtxId}`), `enableExperimentalWorkletSupport` (bool), `msaaSamples` (sent on iOS only),
  plus `style` (`flex: 1`).
- After `onSurfaceCreate`, JS reads the context object from `global.__EXGLContexts[String(id)]`.
  Native C++ installed it there through JSI. `unregisterGLContext` deletes it on unmount.
- In expo-modules-core, `requireOptionalNativeModule` checks `globalThis.expo.modules[name]`, then
  the legacy proxy, then **`TurboModuleRegistry.get(name)`** wrapped by
  `createTurboModuleToExpoProxy`. `requireNativeView` registers host component
  `ViewManagerAdapter_ExpoGL`, and its props/events come from `globalThis.expo.getViewConfig()`.
  Without that, it warns and registers no props or events.

### Shared C++ core (`common/`, about 5,000 lines plus `stb_image.h`)

- C API in `EXGLNativeApi.h`: `EXGLContextCreate`, `EXGLInstallWebGLBindings(runtime)`,
  `EXGLContextPrepare(runtime, id, flushOnGLThread)`, `EXGLContextNeedsRedraw`,
  `EXGLContextDrawEnded`, `EXGLContextFlush`, `EXGLContextSetDefaultFramebuffer`,
  `EXGLContextDestroy`, and the object-mapping functions.
- `EXGLNativeContext`: a batch queue. The JS thread records GL calls as closures (`addToNextBatch`,
  blocking calls, and "futures" for object creation). The GL thread runs them in
  `flush()`. `endFrameEXP()` (`EXWebGLMethodsDraw.cpp`) sets `needsRedraw` and calls
  `flushOnGLThread`, and the platform presents after the flush.
- `EXWebGLRenderer` installs `WebGLRenderingContext`/`WebGL2RenderingContext` constructors and
  constants and creates the per-context JS object (`contextId`, `drawingBufferWidth/Height`,
  `endFrameEXP`, `flushEXP`, ~280 WebGL methods from `EXWebGLMethods.def`).
- `EXGLImageUtils`: `texImage2D(..., {localUri: 'file://...'})` decodes with `stb_image`. This is
  how three.js/expo-three textures load from files.
- Platform-specific code: GLES includes (`pch.h`, `EXGLNativeApi.h`, guarded by
  `__ANDROID__`/`__APPLE__`), the `EXGLSysLog` macro (`EXPlatformUtils.h`), one PVRTC extension
  line on Apple, and one variable-length array (`char localPath[localUri.size()]`,
  `EXGLImageUtils.cpp:132`), which MSVC rejects. Everything else is standard C++20, JSI and GLES 3.0.
- JSI calls it uses: host functions/objects, `global()`, property get/set, `callAsConstructor`,
  `ArrayBuffer::data/size`, `evaluateJavaScript` (once). It never calls
  `createArrayBuffer(MutableBuffer)`.
- The npm package ships `common/` sources, so a consumer can compile them from `node_modules`.

### Platform layers

- **Android** (`GLModule.kt`, `GLView.kt`, `GLContext.java`, `EXGLJniApi.cpp`): `GLView` is a
  `TextureView`. Each context owns a GL thread with EGL. `OnCreate` installs the WebGL bindings on
  the JS runtime. When the surface is available, the GL thread creates the EGL context, then the
  JS thread runs `EXGLContextPrepare` with a flush callback that posts to the GL thread. Then
  `onSurfaceCreate({exglCtxId})` fires. After each flush, if `needsRedraw`, it calls
  `eglSwapBuffers` and `DrawEnded`. There is no MSAA. Headless contexts use a 1×1 pbuffer.
  Snapshots use `glReadPixels`, flip, encode, and write to the cache dir.
- **iOS** (`EXGLContext.mm`, `GLView.swift`): EAGL with an MSAA renderbuffer
  (`SetDefaultFramebuffer`) and a CADisplayLink present.

## 3. How RNW hosts the pieces (New Architecture, 0.85)

- **Fabric component in C++/WinRT.** Codegen produces `codegen/react/components/<Lib>/<Name>.g.h`
  with a `Base<Name>` (`UpdateProps`, `UpdateLayoutMetrics`, `EventEmitter()`, `Initialize`,
  `CreateVisual`) and `Register<Name>NativeComponent(packageBuilder, ...)`.
  `IReactCompositionViewComponentBuilder.SetCreateVisualHandler` returns a
  `Microsoft.UI.Composition.Visual` (WinAppSDK lifted composition). The sample
  `packages/sample-custom-component` (`MovingLight`, `DrawingIsland`) uses
  `view.Compositor().CreateSpriteVisual()`. `ComponentView` exposes `ReactContext`,
  `LayoutMetrics` (with `PointScaleFactor`) and `LayoutMetricsChanged`.
- **TurboModule in C++.** `REACT_MODULE`/`REACT_METHOD` with `ReactPromise`, or
  `AddTurboModuleProvider<T>` for a `facebook::react::TurboModule`. `ReactPackageProvider` registers
  both. Autolinking (`react-native.config.js` → `windows.projects`) adds the vcxproj and the provider
  to the app.
- **JSI access.** `ReactContext::CallInvoker()->invokeAsync([](jsi::Runtime&){...})` runs on the JS
  thread. The older `ExecuteJsi` helper goes through `JSDispatcher` and never runs its callback under
  the New Architecture in 0.85 (verified: the bindings were never installed), so it is not used. The
  `jsi::Runtime&` is `JsiAbiRuntime`, an ABI-stable wrapper over Hermes in
  `Microsoft.ReactNative.dll`. In 0.85.2, only `createArrayBuffer(MutableBuffer)`,
  `instrumentation()` and `setExternalMemoryPressure` are unimplemented, and expo-gl calls none of
  them. `ArrayBuffer::data()` works (`GetArrayBufferData`). Each JSI call crosses a WinRT ABI
  boundary, so it is slower than on Android (see §9).
- **Library template.** `npx react-native init-windows --template cpp-lib` (C++/WinRT DLL,
  `ReactPackageProvider`, codegen), as the RNW docs describe for native module libraries.

## 4. Decision: how `expo-gl`'s JS resolves on Windows

| Option | Pros | Cons |
| --- | --- | --- |
| **A. Shim (recommended).** `expo-gl-windows/metro` adds a resolver rule. On `platform === 'windows'`, `expo` and `expo-modules-core`, when imported from inside `expo-gl`, resolve to `expo-gl-windows/js/expo-shim`. The shim exports `requireNativeModule`/`requireOptionalNativeModule` (through `TurboModuleRegistry`, as expo-modules-core does), `requireNativeView`/`requireNativeViewManager` (returns our codegen host component for `'ExpoGL'`), `CodedError` and `UnavailabilityError`. | Works in any bare RNW app without the Expo runtime. It's small (about 60 lines of JS plus a Metro helper), and the only resolver change is scoped to expo-gl's own imports. expo-gl JS stays unmodified and versioned by the app. Other platforms are untouched. | One Metro line in each consuming app. The shim follows expo-gl's import list, which changed once (56 → 58), so the shim exports both names. npm/pnpm auto-install `expo` as expo-gl's peer, which costs disk space but is never bundled on Windows. |
| B. Build on `kat-tax/expo-windows` (MIT, 3 stars, last push 2026-10-17). It ports expo-modules-core to C++/WinRT and lists expo-gl as unsupported. | The real `expo` runtime on Windows, and one ecosystem for Expo apps. | Its targets are Expo SDK 57 on RNW 0.84 with RN pinned to 0.84.1, which doesn't match RNW 0.85 or SDK 56. It needs `expo-windows init` and `expo/metro-config`, so it doesn't suit bare RNW apps (the user's other apps). It's a single-maintainer dependency, and the library would inherit its whole Expo port. |
| C. Upstream into expo-windows | Shared maintenance. | Same coupling as B, review on someone else's schedule, and nothing usable in bare RNW apps. |

**Choice: A.** It's the smallest complete design and works in every RNW app. Compatibility with B
is kept open: the native module is a TurboModule named `ExpoGL`, which expo-modules-core's own
`requireNativeModule` already finds through `TurboModuleRegistry`. The host component is named
`ViewManagerAdapter_ExpoGL`, the name expo-modules-core computes. An expo-windows app would then
need only a view config for that name. That is a follow-up, not v1.

## 5. Decision: where ANGLE comes from

| Option | Pros | Cons |
| --- | --- | --- |
| **A. `Avalonia.Angle.Windows.Natives` NuGet (recommended).** Version 2.1.27548.20260419, signed, x64/x86/arm64, BSD-3 (ANGLE), built from `github.com/AvaloniaUI/angle`. | Prebuilt and maintained (15.8M downloads). D3D11 backend. Exports `EGL_CreateDeviceANGLE`, `EGL_GetPlatformDisplayEXT`, `EGL_CreatePbufferFromClientBuffer` and the full GLES 3 set (checked with `dumpbin /exports`). No build step or disk cost, and it restores through the NuGet the RNW build already uses. | It's one combined `av_libglesv2.dll` with EGL entry points under ANGLE's internal names (`EGL_Xxx`), and it ships no headers or import library. We add a generated `.def`/import lib for the `gl*` exports, a ~15-function EGL loader, and pinned Khronos/ANGLE headers (BSD/MIT) in `third_party/`. Upgrades follow Avalonia's cadence. |
| B. vcpkg `angle` port (`chromium_7258`) | Standard `libEGL`/`libGLESv2` with headers and import libs. | Needs vcpkg plus a 30–60 minute native build per triplet and several GB of disk. The output still has to ship as prebuilt binaries because consumers shouldn't build ANGLE. |
| C. ANGLE from source (depot_tools/gn) | Newest ANGLE, full control. | 10–20 GB, Chromium tooling, long builds. Not reasonable on this machine (§8). |
| D. Copy `libEGL.dll`/`libGLESv2.dll` from Edge/Chrome/Electron | Zero build. | Unversioned, unsigned for redistribution by us, and changes under us. |

**Choice: A**, with B kept as a fallback if a needed extension or bug fix is missing.

As built: a `PackageReference` failed, because RNW apps' `NuGet.config` lists the react-native Azure
feed first and it answers 401 for this package (NU1301). So `ExpoGLWindows.targets` downloads the
`.nupkg` from nuget.org directly on the first build, checks its pinned SHA-512, and extracts only
`av_libglesv2.dll` and the license into `windows/ExpoGLWindows/angle/<version>/`. Consuming apps need
no NuGet configuration. The DLL is a `None` item with `CopyToOutputDirectory`, so the app collects it
as a child-project output and packages it next to its executable. Marking it as deployment content
instead puts it in the library's PRI index under an `ExpoGLWindows\` prefix, and packaging fails.

## 6. Native design

```
JS (expo-gl, unmodified) ──requireNativeModule('ExpoGL')──► ExpoGLModule (TurboModule, C++/WinRT)
        │                                                     createContextAsync / destroyContextAsync
        │                                                     takeSnapshotAsync
        └──<ViewManagerAdapter_ExpoGL onSurfaceCreate>──► ExpoGLView (Fabric component)
                                                              owns a GLContext
GLContext ── GL thread ── EGL (ANGLE, our D3D11 device) ── pbuffer over a D3D11 texture
          ── expo-gl common/ core (compiled from node_modules/expo-gl/common)
          ── present: CopySubresourceRegion → CompositionDrawingSurface → SpriteVisual brush
```

- **C++ core reuse.** The vcxproj compiles `$(ExpoGlDir)\common\*.cpp`, located from the app's
  installed `expo-gl`, so the core always matches the JS version. It's built unmodified:
  `/FI ExglWindowsPrelude.h` force-includes the GLES 3 headers and defines `EXGLSysLog`
  (`OutputDebugStringA`) before `pch.h`/`EXPlatformUtils.h`. That covers the `__ANDROID__`/
  `__APPLE__` gaps without editing them. The one exception is `EXGLImageUtils.cpp`: it's replaced by
  a Windows file implementing the same `EXGLImageUtils.h`. That file avoids the VLA, maps
  `file:///C:/...` to a UTF-16 path, and decodes with the bundled `stb_image.h`. Reusing expo-gl's
  sources keeps its MIT notice: `THIRD_PARTY_NOTICES.md` names expo-gl (MIT, 650 Industries), ANGLE
  (BSD-3), stb_image (MIT/public domain) and the Khronos headers.
- **GLContext (Windows platform layer, the Android `GLContext.java` equivalent).**
  - It creates one D3D11 device per process (BGRA support) and passes it to ANGLE with
    `eglCreateDeviceANGLE(EGL_D3D11_DEVICE_ANGLE)` →
    `eglGetPlatformDisplayEXT(EGL_PLATFORM_DEVICE_EXT)`. ES 3.0 context, with ES 2.0 as fallback.
  - It runs one GL thread per context (a queue with `eglMakeCurrent`). The flush callback given to
    `EXGLContextPrepare` posts `EXGLContextFlush` to it. After each flush, if `NeedsRedraw`, the
    thread presents and calls `DrawEnded`, like Android.
  - The drawing buffer is a D3D11 `B8G8R8A8` texture wrapped as an EGL pbuffer with
    `eglCreatePbufferFromClientBuffer(EGL_D3D_TEXTURE_ANGLE)`, so the default framebuffer
    (binding 0) is that texture. It's sized in physical pixels (layout size × `PointScaleFactor`) and
    recreated on `UpdateLayoutMetrics`, and `drawingBufferWidth/Height` follow.
  - Present: `glFlush`, then `ICompositionDrawingSurfaceInterop::BeginDraw` hands out the
    surface's D3D11 texture and update offset, `CopySubresourceRegion` copies the frame in, and
    `EndDraw` commits it. All of it runs on the same device and GL thread, so no cross-device sync is
    needed.
  - Headless (`createContextAsync`): a 1×1 pbuffer, no surface, as on Android.
- **Composition.** `CreateVisual` returns a `SpriteVisual`. WinAppSDK's lifted
  `ICompositorInterop` only offers `CreateGraphicsDevice`; there is no swap-chain surface, and
  `Microsoft.UI.Composition.Interop.h` doesn't compile without headers the SDK doesn't ship. So the
  two interop interfaces are declared in `CompositionInterop.h`. The context's D3D11 device becomes a
  `CompositionGraphicsDevice`, which creates a premultiplied `B8G8R8A8` `CompositionDrawingSurface`
  in physical pixels. A `CompositionSurfaceBrush` with `Fill` stretch puts it on the visual. On a
  resize, `ICompositionDrawingSurfaceInterop::Resize` follows the new layout.
- **ExpoGLView (Fabric).** It's codegen'd from `src/ExpoGLViewNativeComponent.ts` (props
  `enableExperimentalWorkletSupport`, `msaaSamples`; event `onSurfaceCreate {exglCtxId}`). On the
  first non-zero layout, it creates the GLContext. Then `CallInvoker` runs `EXGLContextPrepare` on
  the JS thread, and the event emitter sends `onSurfaceCreate`. When the component view is
  destroyed, it destroys the context, matching Android's `onSurfaceTextureDestroyed`.
- **ExpoGLModule (TurboModule).** On initialize, `CallInvoker` →
  `EXGLInstallWebGLBindings`. It implements `createContextAsync`, `destroyContextAsync`, and
  `takeSnapshotAsync`. Snapshots run `glReadPixels` on the GL thread, then flip, then
  encode with WIC (PNG, or JPEG with `compress`). The file goes to the app's temp folder, and the
  method returns `{uri, localUri, width, height}`. `createCameraTextureAsync` and
  `destroyObjectAsync` are left out in v1, so expo-gl throws its own `UnavailabilityError`, as it
  does on web.
- **Parity limits.** Android has no MSAA, and neither does v1: `msaaSamples` is accepted and
  ignored. Worklet support is ignored, because Reanimated's worklet runtime on RNW is out of scope.
  The PVRTC extension is Apple-only.

## 7. Repository layout

```
expo-gl-windows/
  package.json            name "expo-gl-windows"; peer: expo-gl ~56, react-native-windows ^0.85
  react-native.config.js  windows autolinking (vcxproj + ReactPackageProvider)
  metro.js                withExpoGlWindows(config) resolver rule
  js/expo-shim.js         requireNativeModule / requireNativeView / errors
  src/ExpoGLViewNativeComponent.ts   codegen spec
  windows/ExpoGLWindows/  vcxproj, ReactPackageProvider, ExpoGLModule, ExpoGLView, GLContext,
                          ExglWindowsPrelude.h, EXGLImageUtils.windows.cpp, AngleLoader, .targets
  third_party/            Khronos + ANGLE headers (pinned), notices
  example/                RNW 0.85 app: spinning three.js cube + a textured GLB (GLTFLoader)
  DESIGN.md  README.md  THIRD_PARTY_NOTICES.md  LICENSE (MIT)
```

The example uses `three` with `expo-gl` directly, through a small renderer setup like
`expo-three`'s `Renderer`, so it doesn't depend on expo-three's Expo-only asset modules. GLB
textures load the way expo-three loads them on Android: decoded images go to `texImage2D` with
`{localUri}`.

## 8. Toolchain on this machine (checked 2026-11-13)

`rnw-dependencies.ps1` from RNW 0.85.2, check-only run:

| Check | Result |
| --- | --- |
| Windows ≥ 10.0.17763, developer mode, long paths, RAM ≥ 16 GB, Node ≥ 22, Yarn | OK |
| **Visual Studio 2026 (≥ 18.6.1)** with Desktop C++, Windows 11 SDK 22621 and **UWP support components** (`ComponentGroup.UWP.Support`, `UWP.VC`) | **Missing.** Installed: VS 2022 Community **17.6**. RNW 0.82 was the last line on VS 2022, and it needs ≥ 17.11. Late patches of 0.81/0.83/0.84 and all of 0.85 need VS 2026. The New Architecture template still asks for the UWP component groups. |
| **.NET SDK 10.0** | **Missing** (no SDK installed). |
| Free space on current drive > 15 GB | **Warn:** C: 13.5 GB, X: 15.4 GB, D: 50.7 GB free. |

Before Phase 2 can build anything, VS 2026 Community is installed side by side with VS 2022, with
the workloads above, plus the .NET 10 SDK. The VS payload can live on D:, but several GB of shared
components always land on C:, so C: needs space freed first. `rnw-dependencies.ps1 -Install` does
the installs (it needs elevation). The ANGLE choice (§5) avoids any large native build on top.

## 9. Risks and how each is checked

| Risk | Check |
| --- | --- |
| JSI through `JsiAbiRuntime` is slower per call than direct Hermes JSI. | Measure the example's frame time with a three.js scene of a few hundred draw calls. If it's too slow, look for RNW's direct-runtime access for modules built against the same `Microsoft.ReactNative` headers. |
| MSVC rejects other GNU-isms in expo-gl's `common/`. | The first compile shows them. Prefer the prelude/force-include. If a source edit is unavoidable, propose a minimal upstream patch to expo-gl. |
| `ICompositorInterop` not reachable from the RNW component | Fall back to `CompositionDrawingSurface` (§6). |
| Avalonia's ANGLE lacks something three.js needs (ES 3.0 features, float textures) | Read `GL_EXTENSIONS` in the example and fall back to the vcpkg build (§5 B). |
| npm auto-installs `expo` as expo-gl's peer | Documented in README. Never bundled on Windows. |

## 10. Phases after approval

1. **Native module:** library scaffold from the `cpp-lib` template; ANGLE integration; GLContext,
   ExpoGLView, ExpoGLModule; shim and Metro helper.
2. **Example app:** `example/` (RNW 0.85.2) with a spinning cube and a textured GLB through
   `expo-gl`; `npx react-native run-windows` builds and shows it.
3. **README:** install in an existing RNW app (`npm i expo-gl expo-gl-windows`, one Metro line,
   autolinking, rebuild), versions table, limits.

Done when the example builds with `npx react-native run-windows` on this machine and renders
three.js through `expo-gl`'s public API, and another RNW app adds the library by package dependency
plus autolinking.

## Status (2026-11-14)

Approved and built: shim (§4 A), Avalonia ANGLE (§5 A, downloaded directly), expo-gl's core compiled
from `node_modules` (§6). VS 2026 Community 18.12 (on D:) and the .NET 10 SDK are installed.

- The example builds with `npx react-native run-windows` (x64 Debug). Autolinking adds
  `ExpoGLWindows.ReactPackageProvider` and `av_libglesv2.dll` lands beside the app's executable.
- It renders three.js through expo-gl's public API: `OpenGL ES 3.0 (ANGLE 2.1.1)`, a spinning cube
  and the textured, animated `Fox.glb`, checked with `takeSnapshotAsync` frames a second apart.
- Not yet checked: the frame as composited on screen (orientation and scaling of the drawing
  surface), ARM64, Release builds, resize, and frame time (§9).
