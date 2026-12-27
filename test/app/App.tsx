// The screen test/smoke.py drives, at fixed places. It reports what React sees as warnings,
// which the host prints.
import { useEffect, useState } from 'react';
import { Pressable, Text, TextInput, View } from 'react-native';

export default function App() {
  const [presses, setPresses] = useState(0);
  const [text, setText] = useState('');
  useEffect(() => console.warn('smoke: mounted'), []);
  useEffect(() => {
    if (presses) console.warn(`smoke: presses=${presses}`);
  }, [presses]);
  const box = { position: 'absolute', left: 20, width: 200, height: 40 } as const;
  return (
    <View style={{ flex: 1, backgroundColor: '#ffffff' }}>
      <Pressable
        onPress={() => setPresses(presses + 1)}
        style={[box, { top: 20, backgroundColor: '#ff0000' }]}
      >
        <Text>Press</Text>
      </Pressable>
      <TextInput
        value={text}
        onChangeText={(next) => {
          setText(next);
          console.warn(`smoke: text=${next}`);
        }}
        style={[box, { top: 80, padding: 8, backgroundColor: '#e5e7eb' }]}
      />
    </View>
  );
}
