// Where React Native's JavaScript and its C++ networking module do not agree. scripts/stage.sh
// puts this ahead of the app.
import 'react-native';

// The module sends response headers as [name, value] pairs; XMLHttpRequest reads an object.
const setResponseHeaders = XMLHttpRequest.prototype.setResponseHeaders;
XMLHttpRequest.prototype.setResponseHeaders = function (headers) {
  const byName = {};
  for (const [name, value] of headers ?? []) {
    byName[name] = Object.prototype.hasOwnProperty.call(byName, name) ? `${byName[name]}, ${value}` : value;
  }
  setResponseHeaders.call(this, byName);
};

// Without a native Blob, fetch reads a response's text one byte a character. It is UTF-8.
const decode = bytes => {
  let text = '';
  const points = [];
  const flush = () => {
    text += String.fromCodePoint(...points);
    points.length = 0;
  };
  let at = bytes[0] === 0xef && bytes[1] === 0xbb && bytes[2] === 0xbf ? 3 : 0;
  while (at < bytes.length) {
    const first = bytes[at++];
    let more = 0;
    let point = first < 0x80 ? first : 0xfffd;
    // The range of the byte after the first: narrower for some, to refuse overlong forms,
    // surrogates and numbers past the last character.
    let low = 0x80;
    let high = 0xbf;
    if (first >= 0xc2 && first <= 0xf4) {
      more = first >= 0xf0 ? 3 : first >= 0xe0 ? 2 : 1;
      point = first & (0x3f >> more);
      if (first === 0xe0) low = 0xa0;
      if (first === 0xed) high = 0x9f;
      if (first === 0xf0) low = 0x90;
      if (first === 0xf4) high = 0x8f;
    }
    for (; more > 0; more--) {
      // The byte that does not fit is left, to be read on its own.
      if (!(bytes[at] >= low && bytes[at] <= high)) {
        point = 0xfffd;
        break;
      }
      point = (point << 6) | (bytes[at++] & 0x3f);
      low = 0x80;
      high = 0xbf;
    }
    points.push(point);
    if (points.length === 8192) flush();
  }
  flush();
  return text;
};
for (const { prototype } of [Request, Response]) {
  const text = prototype.text;
  prototype.text = function () {
    if (!this._bodyArrayBuffer) return text.call(this);
    return this.arrayBuffer().then(buffer => decode(new Uint8Array(buffer)));
  };
}
