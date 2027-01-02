# Sourced, after env.sh, by the scripts that run Metro. `stage_app <App.tsx>` makes a project in
# $stage that registers the component App.tsx exports by default, and sets $app and $name.
stage_app() {
  local entry
  entry=$(realpath "$1")
  app=$(absolute "$(dirname "$entry")")
  entry=$app/$(basename "$entry")
  name=$(basename "$app")
  stage=$build/stage/$name
  rm -rf "$stage"
  mkdir -p "$stage" "$build/tmp"
  export TMPDIR=$build/tmp

  cp "$root/js/metro.config.js" "$root/js/network.js" "$root/js/frames.js" \
    "$root/js/image.js" "$stage/"
  echo "module.exports = { presets: ['module:@react-native/babel-preset'] };" >"$stage/babel.config.js"
  # React Native's CLI looks for these two in the project's package.json.
  cp "$root/package.json" "$stage/package.json"
  if [[ $dylib == dll ]]; then  # Git's ln copies; a junction needs no rights, as a link would.
    MSYS_NO_PATHCONV=1 cmd /c mklink /J "$(cygpath -w "$stage/node_modules")" \
      "$(cygpath -w "$root/node_modules")" >/dev/null
  else
    ln -s "$root/node_modules" "$stage/node_modules"
  fi
  relative=$(node -p 'const p = require("path"); p.relative(process.argv[1], process.argv[2]).split(p.sep).join("/")' \
    "$stage" "$entry")
cat >"$stage/index.js" <<EOT
import './frames';
import './network';
import { AppRegistry } from 'react-native';
import App from './$relative';

AppRegistry.registerComponent('main', () => App);
EOT
}
