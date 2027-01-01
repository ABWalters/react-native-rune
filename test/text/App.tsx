import React, { useState } from 'react';
import { Pressable, Text, View } from 'react-native';

const line = { fontSize: 24, color: '#000000', width: 200 } as const;
const long = 'wwwwwwwwwwwwwwwwwwwwiiiiiiiiiiiiiiiiiiii';

export default function App() {
  const [cut, setCut] = useState<'tail' | 'head' | 'middle' | 'clip'>('tail');
  const next = { tail: 'head', head: 'middle', middle: 'clip', clip: 'tail' } as const;
  return (
    <View style={{ flex: 1, backgroundColor: '#ffffff' }}>
      {/* A thick line through big text, in a colour of its own. */}
      <View style={{ position: 'absolute', left: 20, top: 20 }}>
        <Text
          style={[line, { textDecorationLine: 'line-through', textDecorationColor: '#0000ff' }]}>
          HHHHHHHH
        </Text>
      </View>
      <View style={{ position: 'absolute', left: 20, top: 70 }}>
        <Text style={line}>
          <Text style={{ backgroundColor: '#00ff00' }}>HHHH</Text> plain
        </Text>
      </View>
      <View style={{ position: 'absolute', left: 20, top: 120 }}>
        <Text
          style={[
            line,
            {
              textShadowColor: '#ff00ff',
              textShadowOffset: { width: 0, height: 40 },
              textShadowRadius: 0,
            },
          ]}>
          HHHHHHHH
        </Text>
      </View>
      <View style={{ position: 'absolute', left: 20, top: 220 }}>
        <Text style={line} numberOfLines={1} ellipsizeMode={cut}>
          {long}
        </Text>
      </View>
      {/* Two lines of a longer text, in a box with room for more. */}
      <View style={{ position: 'absolute', left: 150, top: 290 }}>
        <Text
          style={[line, { height: 100, color: '#ff8000' }]}
          numberOfLines={2}
          ellipsizeMode="clip">
          {'HHHH\nHHHH\nHHHH'}
        </Text>
      </View>
      <Pressable
        style={{ position: 'absolute', left: 20, top: 300, width: 100, height: 50, backgroundColor: '#ff0000' }}
        onPress={() => {
          console.warn(`text: ${next[cut]}`);
          setCut(next[cut]);
        }}
      />
    </View>
  );
}
