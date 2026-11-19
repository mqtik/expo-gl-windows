import { Platform, TurboModuleRegistry } from 'react-native';

import ExpoGLView from '../src/ExpoGLViewNativeComponent';

const nativeViews = { ExpoGL: ExpoGLView };

export class CodedError extends Error {
  constructor(code, message) {
    super(message);
    this.code = code;
  }
}

export class UnavailabilityError extends CodedError {
  constructor(moduleName, propertyName) {
    super(
      'ERR_UNAVAILABLE',
      `The method or property ${moduleName}.${propertyName} is not available on ${Platform.OS}.`
    );
  }
}

export function requireOptionalNativeModule(moduleName) {
  return TurboModuleRegistry.get(moduleName);
}

export function requireNativeModule(moduleName) {
  const nativeModule = requireOptionalNativeModule(moduleName);
  if (!nativeModule) {
    throw new Error(`Cannot find native module '${moduleName}'`);
  }
  return nativeModule;
}

export function requireNativeView(moduleName) {
  const view = nativeViews[moduleName];
  if (!view) {
    throw new Error(`expo-gl-windows provides no native view for '${moduleName}'`);
  }
  return view;
}

export const requireNativeViewManager = requireNativeView;

export { Platform };
