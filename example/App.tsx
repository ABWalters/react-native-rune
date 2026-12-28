// A small task list with made-up data.
import { useState } from 'react';
import { FlatList, Pressable, StyleSheet, Text, TextInput, View } from 'react-native';

type Task = { id: number; title: string; done: boolean };

const titles = ['Water the plants', 'Sharpen pencils', 'Label the jars', 'Fold the maps'];
const seed: Task[] = Array.from({ length: 200 }, (_, i) => ({
  id: i,
  title: `${titles[i % titles.length]} (${i + 1})`,
  done: i % 5 === 1,
}));

export default function App() {
  const [tasks, setTasks] = useState(seed);
  const [draft, setDraft] = useState('');
  const open = tasks.filter((task) => !task.done).length;
  const add = () => {
    if (!draft.trim()) return;
    setTasks([{ id: tasks.length, title: draft.trim(), done: false }, ...tasks]);
    setDraft('');
  };
  const toggle = (id: number) =>
    setTasks(tasks.map((task) => (task.id === id ? { ...task, done: !task.done } : task)));
  return (
    <View style={styles.screen}>
      <Text style={styles.heading}>Tasks</Text>
      <Text style={styles.count}>{open} open</Text>
      <View style={styles.row}>
        <TextInput
          value={draft}
          onChangeText={setDraft}
          placeholder="New task"
          style={styles.input}
        />
        <Pressable onPress={add} style={styles.button}>
          <Text style={styles.buttonText}>Add</Text>
        </Pressable>
      </View>
      <FlatList
        data={tasks}
        keyExtractor={(task) => String(task.id)}
        renderItem={({ item }) => (
          <Pressable onPress={() => toggle(item.id)} style={styles.task}>
            <Text style={[styles.title, item.done && styles.done]}>
              {item.done ? '✓ ' : '○ '}
              {item.title}
            </Text>
          </Pressable>
        )}
      />
    </View>
  );
}

const styles = StyleSheet.create({
  screen: { flex: 1, padding: 16, gap: 8, backgroundColor: '#ffffff' },
  heading: { fontSize: 28, fontWeight: '700', color: '#111827' },
  count: { fontSize: 14, color: '#6b7280' },
  row: { flexDirection: 'row', gap: 8 },
  input: {
    flex: 1, height: 40, paddingHorizontal: 10, fontSize: 16, color: '#111827',
    backgroundColor: '#f3f4f6', borderRadius: 8,
  },
  button: {
    height: 40, paddingHorizontal: 16, justifyContent: 'center', borderRadius: 8,
    backgroundColor: '#1d4ed8',
  },
  buttonText: { fontSize: 16, fontWeight: '600', color: '#ffffff' },
  task: { paddingVertical: 10, borderBottomWidth: 1, borderBottomColor: '#e5e7eb' },
  title: { fontSize: 16, color: '#111827' },
  done: { color: '#9ca3af' },
});
