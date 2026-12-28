// A screen where only a flattened view changes, after a timer, with nothing else to wake the app.
import { useEffect, useState } from 'react';
import { View } from 'react-native';

export default function App() {
  const [width, setWidth] = useState(10);
  useEffect(() => {
    setTimeout(() => setWidth(20), 1000);
  }, []);
  return (
    <View>
      <View
        style={{ width, height: 10 }}
        onLayout={(e) => console.warn(`smoke: laid out ${e.nativeEvent.layout.width}`)}
      />
    </View>
  );
}
