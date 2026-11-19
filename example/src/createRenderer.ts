import type { ExpoWebGLRenderingContext } from 'expo-gl';
import * as THREE from 'three';

export function createRenderer(gl: ExpoWebGLRenderingContext): THREE.WebGLRenderer {
  const width = gl.drawingBufferWidth;
  const height = gl.drawingBufferHeight;
  const canvas = {
    width,
    height,
    clientWidth: width,
    clientHeight: height,
    style: {},
    addEventListener: () => {},
    removeEventListener: () => {},
    getContext: () => gl,
  } as unknown as HTMLCanvasElement;

  const renderer = withoutWebGL1Global(
    () =>
      new THREE.WebGLRenderer({
        canvas,
        context: gl as unknown as WebGL2RenderingContext,
      }),
  );
  renderer.setPixelRatio(1);
  renderer.setSize(width, height, false);
  return renderer;
}

function withoutWebGL1Global<T>(create: () => T): T {
  const scope = globalThis as { WebGLRenderingContext?: unknown };
  const webgl1 = scope.WebGLRenderingContext;
  delete scope.WebGLRenderingContext;
  try {
    return create();
  } finally {
    scope.WebGLRenderingContext = webgl1;
  }
}
