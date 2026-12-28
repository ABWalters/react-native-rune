// The app that uses the example add-on, for test/smoke.py.
import { useRef, useState, type ComponentRef } from 'react';
import { Pressable, Text, View } from 'react-native';
import Swatch, { Commands } from './swatch/SwatchNativeComponent';

export default function App() {
  const swatch = useRef<ComponentRef<typeof Swatch>>(null);
  const [colour, setColour] = useState(0xff0000);
  return (
    <View>
      <Swatch
        ref={swatch}
        style={{ height: 100 }}
        label="pressed"
        colour={colour}
        onSwatchPress={event => {
          console.warn(`addon: presses=${event.nativeEvent.presses}`);
          setColour(0x00ff00);
        }}>
        <View style={{ width: 20, height: 20, backgroundColor: '#000000' }} />
      </Swatch>
      <Pressable
        style={{ height: 100, backgroundColor: '#0000ff' }}
        onPress={() => Commands.reset(swatch.current!)}
      />
    </View>
  );
}
