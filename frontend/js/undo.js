// Undo support: pops the backend undo stack (dsa::Stack) and reports the result.
import { api } from './api.js';
import { toast, toastError } from './components.js';
import { dataChanged } from './store.js';

export async function undoLast(after) {
  try {
    const res = await api.post('/api/undo', {});
    toast('success', 'Action undone', res.message);
    dataChanged();
    if (after) after();
  } catch (err) {
    toastError(err, 'Undo not possible');
  }
}

// Toast with an "Undo" button, shown after reversible operations.
export function toastWithUndo(title, message, after) {
  toast('success', title, message, { action: { label: 'Undo', onClick: () => undoLast(after) } });
}
