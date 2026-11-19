import type { HostComponent, ViewProps } from 'react-native';
import { codegenNativeComponent } from 'react-native';
import type { DirectEventHandler, Int32, WithDefault } from 'react-native/Libraries/Types/CodegenTypes';

type SurfaceCreateEvent = Readonly<{
  exglCtxId: Int32;
}>;

export interface NativeProps extends ViewProps {
  enableExperimentalWorkletSupport?: WithDefault<boolean, false>;
  msaaSamples?: WithDefault<Int32, 4>;
  onSurfaceCreate?: DirectEventHandler<SurfaceCreateEvent>;
}

export default codegenNativeComponent<NativeProps>('ViewManagerAdapter_ExpoGL') as HostComponent<NativeProps>;
