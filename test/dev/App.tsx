// The app test/smoke.py edits while it runs from Metro.
import { useState } from 'react';
import { Image, View } from 'react-native';

export default function App() {
  const [state] = useState(() => Math.floor(Math.random() * 1e9));
  console.warn(`smoke: version=1 state=${state}`);
  return (
    <View>
      <View style={{ height: 200, backgroundColor: '#ff0000' }} />
      <Image source={require('./blue.png')} style={{ height: 100 }} />
    </View>
  );
}
