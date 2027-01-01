import React, { useState } from 'react';
import { ActivityIndicator, Linking, Modal, Pressable, Switch, Text, View } from 'react-native';

const say = (line: string) => console.warn(`controls: ${line}`);

export default function App() {
  const [on, setOn] = useState(false);
  const [open, setOpen] = useState(false);
  React.useEffect(() => {
    Linking.canOpenURL('https://example.com').then(ok => say(`https=${ok}`));
    Linking.canOpenURL('file:///etc/hosts').then(ok => say(`file=${ok}`));
    Linking.openURL('no scheme').catch(() => say('refused'));
  }, []);
  return (
    <View style={{ flex: 1 }}>
      <View style={{ position: 'absolute', left: 20, top: 20 }}>
        <Switch
          value={on}
          onValueChange={value => {
            say(`on=${value}`);
            setOn(value);
          }}
        />
      </View>
      <View style={{ position: 'absolute', left: 120, top: 20 }}>
        <Switch value disabled onValueChange={() => say('disabled changed')} />
      </View>
      <View style={{ position: 'absolute', left: 250, top: 20 }}>
        <ActivityIndicator size="large" color="#ff0000" animating={!open} />
      </View>
      <Pressable
        style={{ position: 'absolute', left: 20, top: 200, width: 100, height: 50, backgroundColor: '#0000ff' }}
        onPress={() => setOpen(true)}
      />
      <Modal
        visible={open}
        transparent
        onShow={() => say('shown')}
        onDismiss={() => say('dismissed')}>
        <View style={{ flex: 1, backgroundColor: '#00ff00' }}>
          <Pressable
            style={{ position: 'absolute', left: 20, top: 300, width: 100, height: 50, backgroundColor: '#000000' }}
            onPress={() => setOpen(false)}>
            <Text>Close</Text>
          </Pressable>
        </View>
      </Modal>
    </View>
  );
}
