// React Native's C++ runs requestAnimationFrame as a timer of no length. These wait for the screen.
import { TurboModuleRegistry } from 'react-native';

const screen = TurboModuleRegistry.getEnforcing('RnFrames');
let waiting = new Map();
let running = new Map();
let last = 0;

function frame() {
  const now = performance.now();
  running = waiting;
  waiting = new Map();
  running.forEach((callback) => {
    try {
      callback(now);
    } catch (error) {
      // Reported as uncaught, and the other callbacks still run.
      setTimeout(() => {
        throw error;
      });
    }
  });
}

global.requestAnimationFrame = (callback) => {
  if (waiting.size === 0) screen.next(frame);
  waiting.set(++last, callback);
  return last;
};
global.cancelAnimationFrame = (id) => {
  waiting.delete(id);
  running.delete(id);
};
