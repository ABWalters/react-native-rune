// The screen test/smoke.py drives, at fixed places. It reports what React sees as warnings,
// which the host prints.
import { useEffect, useState } from 'react';
import { Pressable, Text, TextInput, useWindowDimensions, View } from 'react-native';

export default function App() {
  const [presses, setPresses] = useState(0);
  const [text, setText] = useState('');
  const [secret, setSecret] = useState('');
  const [selection, setSelection] = useState<{ start: number; end: number }>();
  const [agreed, setAgreed] = useState(false);
  const { width } = useWindowDimensions();
  useEffect(() => console.warn('smoke: mounted'), []);
  useEffect(() => console.warn(`smoke: width=${width}`), [width]);
  // A timer that is always due, which input and rendering must get past.
  useEffect(() => {
    const timer = setInterval(() => {}, 0);
    return () => clearInterval(timer);
  }, []);
  useEffect(() => {
    if (presses) console.warn(`smoke: presses=${presses}`);
  }, [presses]);
  const box = { position: 'absolute', left: 20, width: 200, height: 40 } as const;
  return (
    <View style={{ flex: 1, backgroundColor: '#ffffff' }}>
      <Pressable
        onPress={({ nativeEvent: e }) => {
          setPresses(presses + 1);
          console.warn(`smoke: at=${e.locationX},${e.locationY} of ${e.pageX},${e.pageY}`);
        }}
        style={[box, { top: 20, backgroundColor: '#ff0000' }]}
      >
        <Text>Press</Text>
        <Text style={{ display: 'none' }}>Unseen</Text>
      </Pressable>
      <TextInput
        accessibilityLabel="Name"
        aria-busy
        value={text}
        onChangeText={(next) => {
          setText(next);
          console.warn(`smoke: text=${next}`);
        }}
        onKeyPress={({ nativeEvent: e }) => console.warn(`smoke: key=${e.key}`)}
        selection={selection}
        onSelectionChange={({ nativeEvent: { selection: s } }) => {
          console.warn(`smoke: selection=${s.start},${s.end}`);
          // Ask once: a selection that stays set is put back after every move.
          if (s.start === 1 && s.end === 3) setSelection(undefined);
        }}
        style={[box, { top: 80, padding: 8, backgroundColor: '#e5e7eb' }]}
      />
      <TextInput
        autoFocus
        secureTextEntry
        value={secret}
        onChangeText={(next) => {
          setSecret(next);
          console.warn(`smoke: secret=${next}`);
        }}
        onSubmitEditing={({ nativeEvent: e }) => console.warn(`smoke: submitted=${e.text}`)}
        onBlur={() => console.warn('smoke: secret blurred')}
        style={[box, { top: 140, padding: 8, backgroundColor: '#e5e7eb' }]}
      />
      <TextInput
        editable={false}
        defaultValue="fixed"
        onChangeText={(next) => console.warn(`smoke: locked=${next}`)}
        onFocus={() => console.warn('smoke: locked focused')}
        style={[box, { top: 200, padding: 8, backgroundColor: '#e5e7eb' }]}
      />
      <Pressable
        accessibilityRole="button"
        onPress={() => setSelection({ start: 1, end: 3 })}
        style={[box, { top: 260, backgroundColor: '#2563eb' }]}
      >
        <Text>Select</Text>
      </Pressable>
      <Pressable
        role="checkbox"
        aria-checked={agreed}
        accessibilityLabel="Agree"
        accessibilityHint="Accepts the terms"
        onPress={() => {
          setAgreed(!agreed);
          console.warn(`smoke: agreed=${!agreed}`);
        }}
        style={[box, { top: 320, backgroundColor: '#e5e7eb' }]}
      />
      <View aria-hidden style={[box, { top: 370, height: 20 }]}>
        <Text>Decoration</Text>
      </View>
    </View>
  );
}
