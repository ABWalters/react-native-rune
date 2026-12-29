// <Image> from each kind of source and in each resize mode, for test/smoke.py.
import { useState } from 'react';
import { Image, PixelRatio, View, type ImageResizeMode } from 'react-native';

const blue = require('./blue.png');
const green = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAgAAAAICAIAAABLbSncAAAAEElEQVR4nGNg+M+AHQ0tCQDpMD/B9YBzjgAAAABJRU5ErkJggg==';
const box = { width: 100, height: 100 };

function Blue({ mode, tint }: { mode: ImageResizeMode; tint?: string }) {
  return <Image source={blue} style={box} resizeMode={mode} tintColor={tint} />;
}

export default function App() {
  const [swapped, setSwapped] = useState(false);
  console.warn(`images: ratio=${PixelRatio.get()}`);
  return (
    <View>
      <View style={{ flexDirection: 'row' }}>
        <Blue mode="contain" />
        <Blue mode="cover" />
        <Blue mode="stretch" tint="#ff0000" />
        <Blue mode="center" />
      </View>
      <View style={{ flexDirection: 'row' }}>
        <Image
          source={{ uri: green, width: 8, height: 8 }}
          style={box}
          onLoadStart={() => console.warn('images: started')}
          onLoad={({ nativeEvent: { source } }) =>
            console.warn(`images: loaded ${source.width}x${source.height}`)
          }
          onLoadEnd={() => console.warn('images: ended')}
        />
        <Blue mode="repeat" />
        <Image
          source={{ uri: 'file:///nowhere.png' }}
          style={box}
          onError={() => console.warn('images: failed')}
        />
        <Image source={blue} style={[box, { padding: 20 }]} resizeMode="stretch" />
      </View>
      <View style={{ flexDirection: 'row' }}>
        <Image source={{ uri: green, scale: 0.25 }} style={box} resizeMode="center" />
        <Image
          source={swapped ? blue : { uri: green }}
          style={box}
          onLoad={({ nativeEvent: { source } }) => {
            console.warn(`images: swap ${source.width}x${source.height}`);
            setSwapped(true);
          }}
        />
        <Image source={require('./ratio.png')} style={box} />
      </View>
    </View>
  );
}
