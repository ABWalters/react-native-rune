// Bundles an app that may live outside this repository, using this repository's React Native.
// scripts/stage.sh copies this file next to the generated entry point.
const path = require('path');

const root = process.env.RNRUNE_ROOT;
const app = process.env.RNRUNE_APP_DIR;
const modules = path.join(root, 'node_modules');
const { getDefaultConfig, mergeConfig } = require(
  require.resolve('@react-native/metro-config', { paths: [root] }),
);

// One copy of these, even when the app has its own node_modules.
const ours = /^(react|react-native|@react-native)($|\/)/;

module.exports = mergeConfig(getDefaultConfig(__dirname), {
  watchFolders: [modules, app],
  server: {
    // React Native's C++ host layer asks for Android's JavaScript; this host runs iOS's.
    rewriteRequestUrl: (url) => url.replace('platform=android', 'platform=ios'),
  },
  resolver: {
    nodeModulesPaths: [modules],
    resolveRequest: (context, name, platform) => {
      const from = ours.test(name)
        ? { ...context, originModulePath: path.join(root, 'package.json') }
        : context;
      // The host's networking module is the C++ one, which speaks Android's JavaScript.
      const theirs = context.originModulePath.startsWith(
        path.join(modules, 'react-native') + path.sep,
      );
      const wanted = theirs && /\/RCTNetworking$/.test(name) ? `${name}.android` : name;
      return context.resolveRequest(from, wanted, platform);
    },
  },
});
