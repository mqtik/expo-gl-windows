# expo-gl-windows

[`expo-gl`](https://docs.expo.dev/versions/latest/sdk/gl-view/) on React Native Windows. `GLView` and
`ExpoWebGLRenderingContext` work as on Android and iOS, so three.js and other WebGL code render
unchanged. OpenGL ES comes from [ANGLE](https://chromium.googlesource.com/angle/angle) on Direct3D 11,
and frames are presented into the Fabric composition tree.

```tsx
import { GLView } from 'expo-gl';

<GLView
  style={{ flex: 1 }}
  onContextCreate={gl => {
    gl.clearColor(0.1, 0.4, 0.8, 1);
    gl.clear(gl.COLOR_BUFFER_BIT);
    gl.endFrameEXP();
  }}
/>;
```

## Versions

| expo-gl-windows | react-native-windows | react-native | expo-gl | Expo SDK on the same app |
| --- | --- | --- | --- | --- |
| 0.1 | 0.85 | 0.85 | ~56.0.6 | 56 |

New Architecture (Fabric, Hermes) only. x64 and ARM64.

## Install in an existing React Native Windows app

1. Add the packages:

   ```bash
   npm install expo-gl@~56.0.6 expo-gl-windows
   ```

   expo-gl lists `expo` as a peer dependency. npm and pnpm install it automatically. It is never
   bundled on Windows; skip it with `--legacy-peer-deps` if the app doesn't use Expo elsewhere.

2. Route expo-gl's Expo imports to this package on Windows, in `metro.config.js`:

   ```js
   const { withExpoGlWindows } = require('expo-gl-windows/metro');

   module.exports = withExpoGlWindows(mergeConfig(getDefaultConfig(__dirname), config));
   ```

   Only `windows` bundles change. Inside `node_modules/expo-gl`, `expo` and `expo-modules-core`
   resolve to a small shim that finds the `ExpoGL` TurboModule and the `GLView` host component.

3. Rebuild the app: `npx react-native run-windows`. Autolinking adds the `ExpoGLWindows` project
   and its package provider. The first build downloads ANGLE (`av_libglesv2.dll`, about 5 MB) from
   nuget.org, checks its pinned SHA-512, and packages it next to the app's executable. No NuGet
   configuration is needed.

## What works

- `GLView` with `onContextCreate`. The context is WebGL 2 on OpenGL ES 3.0 through ANGLE.
- `gl.endFrameEXP()` presents the frame; `gl.drawingBufferWidth/Height` are in physical pixels.
- `texImage2D(..., { localUri: 'file:///C:/...' })` for PNG and JPEG files, as on Android.
- `GLView.createContextAsync()` / `destroyContextAsync()` for headless contexts.
- `takeSnapshotAsync()` (PNG or JPEG, with `rect`, `flip`, `compress` and `framebuffer`), written
  to the app's temp folder.

Verified on x64 with RNW 0.85.2 and three r187: the example reports
`OpenGL ES 3.0 (ANGLE 2.1.1 git hash: 1c89805903c1)`, and two `takeSnapshotAsync` frames a second
apart show the cube turning and the Fox walking.

## Using three.js

These apply to three.js on React Native in general, not only on Windows:

- three r163+ throws when the context is a `WebGLRenderingContext`, and expo-gl's WebGL 2 context
  inherits from that class. Hide the global while constructing the renderer
  (`example/src/createRenderer.ts`).
- Recent three releases (r187 here) use static class blocks, which the React Native Babel preset
  does not transform. Add `@babel/plugin-transform-class-static-block` to
  `babel.config.js`.
- `GLTFLoader` needs `TextDecoder`. Hermes on RNW may not provide it (`example/src/textDecoder.ts`).

## Limits

- `msaaSamples` is ignored, as on Android. Use post-process antialiasing (FXAA/SMAA) when needed.
- `createCameraTextureAsync` and `destroyObjectAsync` aren't available and throw expo-gl's own
  `UnavailabilityError`.
- `enableExperimentalWorkletSupport` is ignored.
- `drawingBufferWidth/Height` keep the size the view had when the context was created, as on Android.
  After a resize the drawing buffer follows the view, and the app updates its viewport and camera.

## Example

`example/` renders a spinning cube and the animated, textured `Fox.glb` with three.js through
expo-gl:

```bash
cd example
npm install
npx react-native run-windows
```

GLB textures are decoded in JS (`jpeg-js`, `upng-js`) into `DataTexture`s
(`example/src/loadGlb.ts`). React Native has no `Blob` URLs for three's image loaders, and this
path works on every expo-gl platform.

## How it works

See [DESIGN.md](DESIGN.md). In short:

- **JS:** expo-gl's JavaScript is unmodified. Its `expo` imports resolve to `js/expo-shim.js` on Windows.
- **C++ core:** expo-gl's own C++ core (`node_modules/expo-gl/common`) is compiled into the module
  unmodified. `windows/ExpoGLWindows` adds the Windows platform layer.
- **Per context:** each context gets a D3D11 device, an ANGLE display, and a GL thread that runs expo-gl's
  queued GL calls.
- **Drawing and present:** the default framebuffer is a D3D11 texture wrapped as an EGL pbuffer, and
  `endFrameEXP` copies it into a `CompositionDrawingSurface` shown by the component's visual.

## License

MIT. Third-party code and assets: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
