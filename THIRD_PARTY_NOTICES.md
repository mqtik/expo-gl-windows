# Third-party notices

expo-gl-windows compiles, bundles or downloads the following third-party code.

## expo-gl (MIT)

The Windows module compiles expo-gl's C++ core (`common/`) from the expo-gl package installed in
the app, and `windows/ExpoGLWindows/EXGLImageUtils.windows.cpp` is adapted from expo-gl's
`common/EXGLImageUtils.cpp`. Source: https://github.com/expo/expo/tree/main/packages/expo-gl

```
The MIT License (MIT)

Copyright (c) 2015-present 650 Industries, Inc. (aka Expo)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## stb_image (MIT or public domain)

Compiled from `expo-gl/common/stb_image.h`, by Sean Barrett. Its license is at the end of that file.

## ANGLE (BSD 3-Clause)

`windows/ExpoGLWindows/ExpoGLWindows.targets` downloads ANGLE's `av_libglesv2.dll` from the
`Avalonia.Angle.Windows.Natives` NuGet package (built from https://github.com/AvaloniaUI/angle at
commit 1c89805903c1482166356d3b950d474973180e61), and the app ships it. The full license is in
`third_party/angle/LICENSE`.

## Khronos EGL and OpenGL ES headers (Apache 2.0 and MIT)

`third_party/angle/include` holds the EGL, GLES2, GLES3 and KHR headers from the same ANGLE commit.
The EGL and GLES headers are Copyright The Khronos Group Inc., licensed under Apache 2.0
(https://www.apache.org/licenses/LICENSE-2.0). `KHR/khrplatform.h` is under the MIT-style license in
its header. The `*_angle.h` headers are part of ANGLE (BSD 3-Clause).

## Example app assets

`example/assets/Fox.glb` comes from the Khronos glTF Sample Assets
(https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/Fox).
Model by PixelMannen (CC0), rigging and animation by tomkranis (CC BY 4.0), glTF conversion by
@AsoboStudio and @scurest (CC BY 4.0).
