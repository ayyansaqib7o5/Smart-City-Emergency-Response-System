// =============================================================================
//  Reusable UI components and helpers: escaping, formatting, badges, toasts,
//  modals, confirmation dialogs, tables, pagination, form helpers, states.
// =============================================================================
import { icon } from './icons.js';

// ---------------------------------------------------------------- basics
export const $ = (sel, root = document) => root.querySelector(sel);
export const $$ = (sel, root = document) => [...root.querySelectorAll(sel)];

const ESC = { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' };
export function esc(value) {
  return String(value ?? '').replace(/[&<>"']/g, (c) => ESC[c]);
}

export function h(html) {
  const t = document.createElement('template');
  t.innerHTML = html.trim();
  return t.content.firstElementChild;
}

// ---------------------------------------------------------------- formatting
export function fmtDateTime(epoch) {
  if (!epoch) return '-';
  return new Date(epoch * 1000).toLocaleString(undefined, { day: '2-digit', month: 'short', year: 'numeric', hour: '2-digit', minute: '2-digit' });
}
export function fmtDate(epoch) {
  if (!epoch) return '-';
  return new Date(epoch * 1000).toLocaleDateString(undefined, { day: '2-digit', month: 'short', year: 'numeric' });
}
export function fmtTime(epoch) {
  if (!epoch) return '-';
  return new Date(epoch * 1000).toLocaleTimeString(undefined, { hour: '2-digit', minute: '2-digit' });
}
export function timeAgo(epoch) {
  if (!epoch) return '-';
  const s = Math.max(0, Math.floor(Date.now() / 1000 - epoch));
  if (s < 60) return 'just now';
  if (s < 3600) return `${Math.floor(s / 60)} min ago`;
  if (s < 86400) return `${Math.floor(s / 3600)} h ago`;
  const d = Math.floor(s / 86400);
  return d === 1 ? 'yesterday' : `${d} days ago`;
}
export function fmtDuration(seconds) {
  if (!seconds || seconds < 0) return '-';
  const m = Math.round(seconds / 60);
  if (m < 60) return `${m} min`;
  const hh = Math.floor(m / 60);
  return `${hh} h ${m % 60} min`;
}
export function fmtNum(n, digits = 0) {
  if (n === null || n === undefined || Number.isNaN(n)) return '-';
  return Number(n).toLocaleString(undefined, { maximumFractionDigits: digits, minimumFractionDigits: digits });
}
export function fmtBytes(b) {
  if (b < 1024) return `${b} B`;
  if (b < 1048576) return `${(b / 1024).toFixed(1)} KB`;
  return `${(b / 1048576).toFixed(2)} MB`;
}
export function initials(name = '') {
  return name.split(/\s+/).filter(Boolean).slice(0, 2).map((p) => p[0].toUpperCase()).join('') || '?';
}

// ---------------------------------------------------------------- badges
const SEVERITY = { Critical: 'badge-red', High: 'badge-orange', Medium: 'badge-amber', Low: 'badge-sky' };
const STATUS = {
  Pending: 'badge-amber', Assigned: 'badge-blue', 'On The Way': 'badge-violet', Completed: 'badge-green', Cancelled: 'badge-gray',
  Available: 'badge-green', Dispatched: 'badge-blue', Maintenance: 'badge-gray',
  Operational: 'badge-green', Closed: 'badge-gray', Full: 'badge-red', Limited: 'badge-amber',
  Active: 'badge-green', Inactive: 'badge-gray',
};
export function severityBadge(s) { return `<span class="badge ${SEVERITY[s] || 'badge-gray'}">${esc(s)}</span>`; }
export function statusBadge(s) { return `<span class="badge ${STATUS[s] || 'badge-gray'}">${esc(s)}</span>`; }
export function sampleBadge(isSample) { return isSample ? '<span class="badge badge-sample" title="Demonstration record">Sample</span>' : ''; }

export const TYPE_ICON = { Medical: 'heart-pulse', Fire: 'flame', Police: 'shield', Ambulance: 'ambulance', 'Fire Truck': 'truck', 'Police Vehicle': 'car' };
export const TYPE_CLASS = { Medical: 'medical', Fire: 'fire', Police: 'police', Ambulance: 'medical', 'Fire Truck': 'fire', 'Police Vehicle': 'police' };
export function typeIcon(type, small = false) {
  return `<span class="type-icon ${TYPE_CLASS[type] || ''}" ${small ? 'style="width:26px;height:26px"' : ''}>${icon(TYPE_ICON[type] || 'circle-dot', 'icon-sm')}</span>`;
}
export const TYPE_COLORS = { Medical: '#38bdf8', Fire: '#f97316', Police: '#818cf8' };
export const SEVERITY_COLORS = { Critical: '#ef4444', High: '#f97316', Medium: '#f59e0b', Low: '#38bdf8' };
export const STATUS_COLORS = { Pending: '#f59e0b', Assigned: '#3b82f6', 'On The Way': '#a78bfa', Completed: '#22c55e', Cancelled: '#64748b' };

// ---------------------------------------------------------------- toasts
function toastStack() {
  let s = $('.toast-stack');
  if (!s) { s = h('<div class="toast-stack" role="status" aria-live="polite"></div>'); document.body.appendChild(s); }
  return s;
}
const TOAST_ICON = { success: 'circle-check', error: 'circle-x', info: 'info', warning: 'triangle-alert' };
export function toast(type, title, message = '', { action, timeout = 4800 } = {}) {
  const el = h(`<div class="toast ${type}">
      <div class="t-icon">${icon(TOAST_ICON[type] || 'info', 'icon-sm')}</div>
      <div class="t-body"><div class="t-title">${esc(title)}</div>${message ? `<div class="t-msg">${esc(message)}</div>` : ''}
      ${action ? `<div class="t-actions"><button class="btn btn-xs btn-outline" data-act>${icon('undo-2', 'icon-sm')}${esc(action.label)}</button></div>` : ''}</div>
      <button class="t-close" aria-label="Dismiss">${icon('x', 'icon-sm')}</button></div>`);
  const close = () => { el.classList.add('leaving'); setTimeout(() => el.remove(), 200); };
  el.querySelector('.t-close').onclick = close;
  if (action) el.querySelector('[data-act]').onclick = () => { close(); action.onClick(); };
  toastStack().appendChild(el);
  if (timeout) setTimeout(close, action ? timeout + 3000 : timeout);
  return close;
}
export function toastError(err, title = 'Something went wrong') {
  toast('error', title, err && err.message ? err.message : String(err));
}

// ---------------------------------------------------------------- modal
let openModals = 0;
export function openModal({ title, subtitle = '', body = '', footer = '', size = '', onClose } = {}) {
  const backdrop = h(`<div class="modal-backdrop">
      <div class="modal ${size}" role="dialog" aria-modal="true" aria-label="${esc(title)}">
        <div class="modal-header"><div><h3>${esc(title)}</h3>${subtitle ? `<p>${subtitle}</p>` : ''}</div>
          <button class="action-btn" data-close aria-label="Close">${icon('x')}</button></div>
        <div class="modal-body"></div>
        ${footer !== null ? '<div class="modal-footer"></div>' : ''}
      </div></div>`);
  const bodyEl = backdrop.querySelector('.modal-body');
  const footerEl = backdrop.querySelector('.modal-footer');
  if (typeof body === 'string') bodyEl.innerHTML = body; else if (body) bodyEl.appendChild(body);
  if (footerEl) {
    if (typeof footer === 'string') footerEl.innerHTML = footer || '<button class="btn btn-outline" data-close>Close</button>';
    else footerEl.appendChild(footer);
  }
  const prevFocus = document.activeElement;
  const close = () => {
    backdrop.remove();
    openModals = Math.max(0, openModals - 1);
    document.removeEventListener('keydown', onKey);
    if (prevFocus && prevFocus.focus) prevFocus.focus();
    if (onClose) onClose();
  };
  const onKey = (e) => { if (e.key === 'Escape' && backdrop === $$('.modal-backdrop').pop()) close(); };
  document.addEventListener('keydown', onKey);
  backdrop.addEventListener('mousedown', (e) => { if (e.target === backdrop) close(); });
  backdrop.addEventListener('click', (e) => { if (e.target.closest('[data-close]')) close(); });
  document.body.appendChild(backdrop);
  openModals++;
  setTimeout(() => { const f = backdrop.querySelector('input:not([type=hidden]), select, textarea, .btn-primary'); if (f) f.focus(); }, 30);
  return { el: backdrop, body: bodyEl, footer: footerEl, close };
}

// Promise-based confirmation dialog used before destructive operations.
export function confirmDialog({ title, message, confirmLabel = 'Confirm', danger = true, extraHtml = '' }) {
  return new Promise((resolve) => {
    let done = false;
    const m = openModal({
      title,
      body: `<div class="confirm-icon ${danger ? '' : 'info'}">${icon(danger ? 'triangle-alert' : 'info', 'icon-lg')}</div>
             <p style="color:var(--text-2)">${message}</p>${extraHtml}`,
      footer: `<button class="btn btn-outline" data-close>Cancel</button>
               <button class="btn ${danger ? 'btn-danger' : 'btn-primary'}" data-ok>${esc(confirmLabel)}</button>`,
      onClose: () => { if (!done) resolve(null); },
    });
    m.el.querySelector('[data-ok]').onclick = () => {
      done = true;
      const data = {};
      m.el.querySelectorAll('[name]').forEach((inp) => { data[inp.name] = inp.type === 'checkbox' ? inp.checked : inp.value; });
      m.close();
      resolve(data);
    };
  });
}

// ---------------------------------------------------------------- forms
export function field({ name, label, type = 'text', required = false, value = '', placeholder = '', options = null, hint = '', full = false, attrs = '' }) {
  const id = `f_${name}_${Math.random().toString(36).slice(2, 7)}`;
  let control;
  if (options) {
    control = `<select class="select" id="${id}" name="${name}" ${attrs}>${options.map((o) => {
      const [v, l] = Array.isArray(o) ? o : [o, o];
      return `<option value="${esc(v)}" ${String(v) === String(value) ? 'selected' : ''}>${esc(l)}</option>`;
    }).join('')}</select>`;
  } else if (type === 'textarea') {
    control = `<textarea class="textarea" id="${id}" name="${name}" placeholder="${esc(placeholder)}" ${attrs}>${esc(value)}</textarea>`;
  } else {
    control = `<input class="input" id="${id}" name="${name}" type="${type}" value="${esc(value)}" placeholder="${esc(placeholder)}" ${attrs}>`;
  }
  return `<div class="field ${full ? 'full' : ''}" data-field="${name}">
    <label for="${id}">${esc(label)}${required ? '<span class="req">*</span>' : ''}</label>
    ${control}${hint ? `<div class="hint">${esc(hint)}</div>` : ''}</div>`;
}

export function formData(form) {
  const out = {};
  form.querySelectorAll('[name]').forEach((el) => {
    if (el.type === 'checkbox') out[el.name] = el.checked;
    else out[el.name] = el.value;
  });
  return out;
}

export function clearErrors(root) {
  root.querySelectorAll('.field-error').forEach((e) => e.remove());
  root.querySelectorAll('.has-error').forEach((e) => e.classList.remove('has-error'));
  root.querySelectorAll('.form-alert[data-generated]').forEach((e) => e.remove());
}

// Shows backend validation errors next to the matching fields.
export function showErrors(root, err) {
  clearErrors(root);
  const fields = (err && err.fields) || {};
  let placed = 0;
  Object.entries(fields).forEach(([name, msg]) => {
    const f = root.querySelector(`[data-field="${name}"]`);
    if (!f || !msg) return;
    f.classList.add('has-error');
    f.insertAdjacentHTML('beforeend', `<div class="field-error">${icon('info', 'icon-sm')}${esc(msg)}</div>`);
    placed++;
  });
  if (!placed || err.code !== 'VALIDATION_ERROR') {
    root.insertAdjacentHTML('afterbegin', `<div class="form-alert mb-2" data-generated>${icon('triangle-alert', 'icon-sm')}<div>${esc(err.message || 'Request failed')}</div></div>`);
  }
  const first = root.querySelector('.has-error input, .has-error select, .has-error textarea');
  if (first) first.focus();
}

// Client-side required-field check (backend validates again).
export function requireFields(root, names, labels = {}) {
  const fields = {};
  names.forEach((n) => {
    const el = root.querySelector(`[name="${n}"]`);
    if (el && !String(el.value).trim()) fields[n] = `${labels[n] || 'This field'} is required.`;
  });
  return Object.keys(fields).length ? { code: 'VALIDATION_ERROR', message: 'Please complete the required fields.', fields } : null;
}

export async function withBusy(button, fn) {
  const original = button.innerHTML;
  button.disabled = true;
  button.innerHTML = `<span class="spinner"></span>${button.dataset.busy || 'Saving...'}`;
  try { return await fn(); } finally { button.disabled = false; button.innerHTML = original; }
}

// ---------------------------------------------------------------- states
export const loadingHtml = (text = 'Loading...') => `<div class="loading-block"><span class="spinner"></span>${esc(text)}</div>`;
export function emptyHtml(title, text = '', iconName = 'boxes') {
  return `<div class="empty-state"><div class="e-icon">${icon(iconName, 'icon-lg')}</div><h4>${esc(title)}</h4>${text ? `<p>${esc(text)}</p>` : ''}</div>`;
}
export function errorHtml(err, retry = false) {
  return `<div class="empty-state error-state"><div class="e-icon">${icon('triangle-alert', 'icon-lg')}</div>
    <h4>Could not load data</h4><p>${esc(err && err.message ? err.message : String(err))}</p>
    ${retry ? '<button class="btn btn-sm btn-outline mt-1" data-retry>' + icon('refresh-cw', 'icon-sm') + 'Try again</button>' : ''}</div>`;
}

// ---------------------------------------------------------------- tables
/**
 * Renders a data table.
 * columns: [{ key, label, sortable, render(row), className }]
 * opts: { sort: {field, order}, onSort(field), onRowClick(row), empty }
 */
export function renderTable(container, columns, rows, opts = {}) {
  if (!rows.length) {
    container.innerHTML = opts.empty || emptyHtml('No records found', 'Try changing the search or filters.', 'search');
    return;
  }
  const sort = opts.sort || {};
  const head = columns.map((c) => {
    const sorted = c.sortable && sort.field === c.key;
    const arrow = c.sortable ? `<span class="sort-arrow">${sorted ? (sort.order === 'desc' ? '▼' : '▲') : '▲▼'}</span>` : '';
    return `<th class="${c.sortable ? 'sortable' : ''} ${sorted ? 'sorted' : ''} ${c.className || ''}" data-key="${c.key}">${esc(c.label)}${arrow}</th>`;
  }).join('');
  const body = rows.map((r, i) => `<tr data-i="${i}" class="${opts.onRowClick ? 'clickable' : ''}">${columns.map((c) =>
    `<td class="${c.className || ''}">${c.render ? c.render(r) : esc(r[c.key])}</td>`).join('')}</tr>`).join('');
  container.innerHTML = `<div class="table-wrap"><table class="data-table"><thead><tr>${head}</tr></thead><tbody>${body}</tbody></table></div>`;
  if (opts.onSort) {
    container.querySelectorAll('th.sortable').forEach((th) => { th.onclick = () => opts.onSort(th.dataset.key); });
  }
  if (opts.onRowClick) {
    container.querySelectorAll('tbody tr').forEach((tr) => {
      tr.addEventListener('click', (e) => {
        if (e.target.closest('button, a, input, select')) return;
        opts.onRowClick(rows[Number(tr.dataset.i)]);
      });
    });
  }
}

export function renderPagination(container, { page, pageSize, total }, onPage) {
  const pages = Math.max(1, Math.ceil(total / pageSize));
  if (total === 0) { container.innerHTML = ''; return; }
  const from = (page - 1) * pageSize + 1;
  const to = Math.min(total, page * pageSize);
  const nums = [];
  for (let p = Math.max(1, page - 2); p <= Math.min(pages, page + 2); p++) nums.push(p);
  container.innerHTML = `<div class="pagination"><span class="muted small">Showing <b>${from}-${to}</b> of <b>${total}</b></span>
    <div class="pages"><button class="page-btn" data-p="${page - 1}" ${page <= 1 ? 'disabled' : ''}>${icon('chevron-left', 'icon-sm')}</button>
    ${nums.map((p) => `<button class="page-btn ${p === page ? 'active' : ''}" data-p="${p}">${p}</button>`).join('')}
    <button class="page-btn" data-p="${page + 1}" ${page >= pages ? 'disabled' : ''}>${icon('chevron-right', 'icon-sm')}</button></div></div>`;
  container.querySelectorAll('[data-p]').forEach((b) => { b.onclick = () => onPage(Number(b.dataset.p)); });
}

// Small note showing which custom algorithm served the list.
export function algoNote(meta) {
  if (!meta || !meta.sort) return '';
  const s = meta.sort;
  const search = meta.search && meta.search.method !== 'none'
    ? `<span>${icon('search')} Search: <b>${esc(meta.search.method)} search</b> · ${fmtNum(meta.search.comparisons)} comparisons</span>` : '';
  return `<span>${icon('arrow-up-down')} Sorted by <b>${esc(s.field)}</b> (${esc(s.order)}) using <b>${esc(s.algorithm)} sort</b> · ${fmtNum(s.comparisons)} comparisons, ${fmtNum(s.moves)} moves</span>${search}`;
}

export const SORT_ALGOS = [['merge', 'Merge sort'], ['quick', 'Quick sort'], ['heap', 'Heap sort'], ['insertion', 'Insertion sort'], ['selection', 'Selection sort'], ['bubble', 'Bubble sort']];

export function debounce(fn, ms = 300) {
  let t;
  return (...args) => { clearTimeout(t); t = setTimeout(() => fn(...args), ms); };
}

// Dropdown menu anchored to an element.
export function openMenu(anchor, html, { align = 'right' } = {}) {
  closeMenus();
  const m = h(`<div class="menu">${html}</div>`);
  document.body.appendChild(m);
  const r = anchor.getBoundingClientRect();
  const w = m.offsetWidth;
  m.style.top = `${r.bottom + 8}px`;
  m.style.left = `${Math.max(8, align === 'right' ? r.right - w : r.left)}px`;
  setTimeout(() => document.addEventListener('mousedown', outside), 0);
  function outside(e) { if (!m.contains(e.target) && !anchor.contains(e.target)) closeMenus(); }
  m._cleanup = () => document.removeEventListener('mousedown', outside);
  return m;
}
export function closeMenus() {
  $$('.menu').forEach((m) => { if (m._cleanup) m._cleanup(); m.remove(); });
}

// Chart.js shared defaults for the dark theme.
export function chartDefaults() {
  if (!window.Chart) return false;
  const C = window.Chart;
  C.defaults.color = '#94a3b8';
  C.defaults.borderColor = 'rgba(148,163,184,0.12)';
  C.defaults.font.family = getComputedStyle(document.body).fontFamily;
  C.defaults.font.size = 12;
  C.defaults.plugins.legend.labels.boxWidth = 10;
  C.defaults.plugins.legend.labels.boxHeight = 10;
  C.defaults.plugins.legend.labels.usePointStyle = true;
  C.defaults.plugins.tooltip.backgroundColor = '#0f172a';
  C.defaults.plugins.tooltip.borderColor = 'rgba(148,163,184,0.25)';
  C.defaults.plugins.tooltip.borderWidth = 1;
  C.defaults.plugins.tooltip.padding = 10;
  C.defaults.maintainAspectRatio = false;
  return true;
}
