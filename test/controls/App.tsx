import React, { useState } from 'react';
import {
  ActivityIndicator,
  Alert,
  Appearance,
  Image,
  Linking,
  Modal,
  Pressable,
  ScrollView,
  Switch,
  Text,
  useColorScheme,
  View,
} from 'react-native';

const say = (line: string) => console.warn(`controls: ${line}`);

export default function App() {
  const [on, setOn] = useState(false);
  const [open, setOpen] = useState(false);
  const scheme = useColorScheme();
  React.useEffect(() => say(`scheme=${scheme}`), [scheme]);
  React.useEffect(() => {
    Linking.canOpenURL('https://example.com').then(ok => say(`https=${ok}`));
    Linking.canOpenURL('unheard-of:thing').then(ok => say(`unheard=${ok}`));
    Linking.openURL('https://example.com/?a=1&b=$(id)').then(() => say('opened'));
    Linking.openURL('no scheme').catch(() => say('refused'));
    Linking.openURL('unheard-of:thing').catch(() => say('unhandled'));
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
        onPress={() => {
          say('opening');
          setOpen(true);
        }}
      />
      <Pressable
        style={{ position: 'absolute', left: 250, top: 200, width: 100, height: 50, backgroundColor: '#888888' }}
        onHoverIn={() => say('hover in')}
        onHoverOut={() => say('hover out')}>
        {/* Moving onto a child is not leaving. */}
        <View
          style={{ width: 50, height: 50, backgroundColor: '#444444' }}
          onPointerEnter={() => say('child entered')}
        />
      </Pressable>
      <Pressable
        style={{ position: 'absolute', left: 150, top: 200, width: 50, height: 50, backgroundColor: '#ffff00' }}
        onPress={() => {
          Alert.alert('Delete it?', 'This cannot be undone.', [
            {
              text: 'Keep',
              style: 'cancel',
              onPress: () => {
                say('kept');
                Appearance.setColorScheme('dark'); // the app's own choice, which listeners hear
              },
            },
            { text: 'Delete', style: 'destructive', onPress: () => say('deleted') },
          ]);
        }}
      />
      <Image
        style={{ position: 'absolute', left: 250, top: 300, width: 50, height: 50 }}
        source={{
          uri: 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGP4z8AAAAMBAQDJ/pLvAAAAAElFTkSuQmCC',
        }}
        onPointerEnter={() => say('image entered')}
        onError={() => say('image error')}
      />
      {/* In a row that is scrolled out of sight, which must not take the modal with it. */}
      <ScrollView style={{ position: 'absolute', left: 0, top: 100, width: 10, height: 10 }}>
        <View style={{ marginTop: 200, height: 20 }}>
          <Modal
            visible={open}
            transparent
            onShow={() => say('shown')}
            onRequestClose={() => {
              say('close requested');
              setOpen(false);
            }}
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
      </ScrollView>
    </View>
  );
}
