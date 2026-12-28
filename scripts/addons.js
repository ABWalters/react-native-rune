// usage: node scripts/addons.js <app dir> <crate dir>
// Writes a crate that builds the drawing library with the app's add-ons: the dependencies in its
// package.json whose own package.json has "rnrune". Writes nothing if it has none.
const fs = require('fs');
const path = require('path');

const [app, out] = process.argv.slice(2);
const root = path.dirname(__dirname);
const read = file => JSON.parse(fs.readFileSync(file, 'utf8'));
const toml = value => JSON.stringify(path.resolve(value));

const manifest = path.join(app, 'package.json');
const dependencies = fs.existsSync(manifest) ? read(manifest).dependencies ?? {} : {};
const addons = Object.entries(dependencies).flatMap(([name, spec]) => {
  const installed = path.join(app, 'node_modules', name);
  const dir = spec.startsWith('file:') ? path.resolve(app, spec.slice(5)) : installed;
  const file = path.join(dir, 'package.json');
  const addon = fs.existsSync(file) ? read(file).rnrune : undefined;
  if (!addon) return [];
  const crate = path.join(dir, addon.crate);
  const found = fs.readFileSync(path.join(crate, 'Cargo.toml'), 'utf8').match(/^name\s*=\s*"(.+)"/m);
  return [{ crate, package: found[1] }];
});
if (addons.length === 0) process.exit(0);

fs.mkdirSync(path.join(out, 'src'), { recursive: true });
const lines = addons.map(
  (a, i) => `addon${i} = { package = ${JSON.stringify(a.package)}, path = ${toml(a.crate)} }`,
);
fs.writeFileSync(
  path.join(out, 'Cargo.toml'),
  `# Written by scripts/addons.js.
[package]
name = "rn-rune-app"
version = "0.0.0"
edition = "2024"
publish = false

[lib]
crate-type = ["cdylib"]

[dependencies]
rn-rune = { path = ${toml(path.join(root, 'rune'))} }
${lines.join('\n')}

[patch.crates-io]
rn-rune-sdk = { path = ${toml(path.join(root, 'rune/sdk'))} }

[workspace]
`,
);
fs.writeFileSync(
  path.join(out, 'src/lib.rs'),
  `// Written by scripts/addons.js.
pub use rn_rune::*;

#[unsafe(no_mangle)]
pub extern "C" fn rn_backend_register_addons() {
${addons.map((_, i) => `    addon${i}::register();`).join('\n')}
}
`,
);
// The versions this repository builds with; cargo adds what the add-ons need.
fs.copyFileSync(path.join(root, 'rune/Cargo.lock'), path.join(out, 'Cargo.lock'));
