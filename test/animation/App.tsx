// A box moved and faded by the native driver, beside one moved by JavaScript. Says how fast frames
// come, and whether they stop when nothing moves.
import React, { useEffect, useRef } from 'react';
import { Animated, Easing, Pressable, View } from 'react-native';

const say = (what: string) => console.warn(`animation: ${what}`);

export default function App() {
  const native = useRef(new Animated.Value(0)).current;
  const js = useRef(new Animated.Value(0)).current;
  useEffect(() => {
    // The first few are not timed: the first drawing can take seconds on a software GPU.
    let frames = -5;
    let start = 0;
    const count = () => {
      frames += 1;
      if (frames === 0) start = performance.now();
      if (frames <= 0 || performance.now() - start < 1000) requestAnimationFrame(count);
      else {
        say(`frames ${frames}`);
        move();
      }
    };
    requestAnimationFrame(count);
    const cancelled = requestAnimationFrame(() => say('a cancelled frame ran'));
    cancelAnimationFrame(cancelled);
    const move = () => {
    // Held half-way long enough for a test to look.
    const stops = (value: Animated.Value, useNativeDriver: boolean) =>
      Animated.sequence([
        Animated.timing(value, { toValue: 0.5, duration: 500, easing: Easing.linear, useNativeDriver }),
        Animated.delay(3000),
        Animated.timing(value, { toValue: 1, duration: 500, easing: Easing.linear, useNativeDriver }),
      ]);
    setTimeout(() => say('half way'), 1500);
    Animated.parallel([stops(native, true), stops(js, false)]).start(({ finished }) =>
      say(`done ${finished}`),
    );
    };
  }, [native, js]);
  const across = { inputRange: [0, 1], outputRange: [0, 200] };
  return (
    <View style={{ flex: 1, backgroundColor: 'white' }}>
      <Animated.View
        style={{ width: 100, height: 100, backgroundColor: 'red', transform: [{ translateX: native.interpolate(across) }] }}
      />
      <Animated.View style={{ width: 100, height: 100, backgroundColor: 'blue', marginLeft: js.interpolate(across) }} />
      <View style={{ flexDirection: 'row' }}>
        <View style={{ width: 100, height: 100, backgroundColor: 'red', transform: [{ scale: 0.5 }] }} />
        <View style={{ width: 100, height: 100, backgroundColor: 'red', transform: [{ rotate: '45deg' }] }} />
        <Animated.View
          style={{ width: 100, height: 100, backgroundColor: 'red', opacity: native.interpolate({ inputRange: [0, 0.5, 1], outputRange: [1, 1, 0] }) }}
        />
      </View>
      <Pressable
        onPress={() => say('pressed')}
        style={{ width: 100, height: 100, backgroundColor: 'blue', transform: [{ translateX: 250 }] }}
      />
    </View>
  );
}
