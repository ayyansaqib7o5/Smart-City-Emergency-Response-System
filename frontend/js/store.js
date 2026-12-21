// Shared in-memory application state (never persisted to localStorage except
// the optional "remember username" preference handled by auth.js).
import { api } from './api.js';

export const store = {
  me: null,            // current admin (public fields only)
  session: null,       // session timing info
  network: null,       // cached city network {locations, roads}
  listeners: new Set(),
};

export async function getNetwork(force = false) {
  if (!store.network || force) {
    const [locs, roads] = await Promise.all([api.get('/api/city/locations'), api.get('/api/city/roads')]);
    store.network = { locations: locs.items, roads: roads.items };
  }
  return store.network;
}

export function locationOptions(includeBlank = true) {
  const locs = (store.network && store.network.locations) || [];
  const opts = locs.map((l) => [l.id, `${l.name}${l.name === l.id ? '' : ` (${l.id})`}`]);
  return includeBlank ? [['', 'Select location'], ...opts] : opts;
}

export function locationName(id) {
  const l = store.network && store.network.locations.find((x) => x.id === id);
  return l ? l.name : id;
}

// Simple pub/sub so the shell can refresh badges after data changes.
export function onDataChanged(fn) { store.listeners.add(fn); return () => store.listeners.delete(fn); }
export function dataChanged() { store.listeners.forEach((fn) => { try { fn(); } catch { /* ignore */ } }); }
