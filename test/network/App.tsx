// Run by test/smoke.py, which puts its server's address where it says SERVER.
import React, { useEffect } from 'react';
import { Image, View } from 'react-native';

const say = (line: string) => console.warn(`network: ${line}`);

async function requests() {
  const json = await fetch('SERVER/json');
  say(`json ${json.status} ${(await json.json()).word} ${json.headers.get('x-test')}`);
  say(`moved ${(await (await fetch('SERVER/moved')).json()).word}`);
  const bytes = await (await fetch('SERVER/bytes')).arrayBuffer();
  say(`bytes ${new Uint8Array(bytes).join(',')}`);
  const missing = await fetch('SERVER/nothing');
  say(`missing ${missing.status} ${missing.ok}`);

  const post = await fetch('SERVER/echo', {
    method: 'POST',
    headers: { 'X-Sent': 'a', 'Content-Type': 'text/plain' },
    body: 'sent é',
  });
  say(`post ${await post.text()}`);
  await new Promise<void>(done => {
    const xhr = new XMLHttpRequest();
    xhr.open('GET', 'SERVER/words');
    xhr.onload = () => {
      say(`xhr ${xhr.responseText} ${xhr.getResponseHeader('X-Test')}`);
      done();
    };
    xhr.send();
  });
  say(`words ${await (await fetch('SERVER/words')).text()}`);
  const broken = await (await fetch('SERVER/broken')).text();
  say(`broken ${Array.from(broken, c => c.codePointAt(0)!.toString(16)).join(' ')}`);
  const data = new FormData();
  data.append('a field', 'value');
  data.append('file', { uri: 'FILE', name: 'a.txt', type: 'text/plain' } as any);
  const form = await fetch('SERVER/echo', { method: 'POST', headers: { 'X-Sent': 'b' }, body: data });
  say(`form ${await form.text()}`);

  const abort = new AbortController();
  setTimeout(() => abort.abort(), 100);
  await fetch('SERVER/slow', { signal: abort.signal }).catch(e => say(`aborted ${e.name}`));
  await new Promise<void>(done => {
    const xhr = new XMLHttpRequest();
    xhr.open('GET', 'SERVER/slow');
    xhr.timeout = 100;
    xhr.ontimeout = () => {
      say('timed out');
      done();
    };
    xhr.send();
  });
  // Nothing listens on port 1.
  await fetch('http://127.0.0.1:1/').catch(e => say(`refused ${e.name}`));
}

export default function App() {
  useEffect(() => {
    requests().catch(e => say(`failed ${e}`));
  }, []);
  return (
    <View>
      <Image
        source={{ uri: 'SERVER/red.png' }}
        style={{ width: 100, height: 100 }}
        onLoad={e => say(`image ${e.nativeEvent.source.width}x${e.nativeEvent.source.height}`)}
      />
    </View>
  );
}
