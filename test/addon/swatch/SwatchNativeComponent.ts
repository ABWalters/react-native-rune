import type * as React from 'react';
import {
  codegenNativeCommands,
  codegenNativeComponent,
  type CodegenTypes,
  type HostComponent,
  type ViewProps,
} from 'react-native';

export interface NativeProps extends ViewProps {
  label?: string;
  colour?: CodegenTypes.Int32;
  onSwatchPress?: CodegenTypes.DirectEventHandler<Readonly<{ presses: CodegenTypes.Int32 }>>;
}

type Swatch = HostComponent<NativeProps>;

interface NativeCommands {
  reset: (ref: React.ElementRef<Swatch>) => void;
}

export const Commands = codegenNativeCommands<NativeCommands>({ supportedCommands: ['reset'] });

export default codegenNativeComponent<NativeProps>('RnrSwatch') as Swatch;
