// Emergency Management - register, list, search, filter, sort, view, edit, delete.
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtDateTime, timeAgo, fmtNum, severityBadge, statusBadge, typeIcon, sampleBadge, renderTable, renderPagination,
  algoNote, SORT_ALGOS, debounce, loadingHtml, errorHtml, openModal, confirmDialog, field, formData, showErrors,
  clearErrors, withBusy, toast, toastError, requireFields, fmtDuration,
} from './components.js';
import { locationOptions, getNetwork, dataChanged } from './store.js';
import { toastWithUndo } from './undo.js';

const TYPES = ['Medical', 'Fire', 'Police'];
const SEVERITIES = ['Critical', 'High', 'Medium', 'Low'];
const STATUSES = ['Pending', 'Assigned', 'On The Way', 'Completed', 'Cancelled'];

function dayStart(v) { return v ? Math.floor(new Date(v + 'T00:00:00').getTime() / 1000) : ''; }
function dayEnd(v) { return v ? Math.floor(new Date(v + 'T23:59:59').getTime() / 1000) : ''; }

async function render(el, params) {
  const state = {
    q: params.q || '', type: params.type || '', severity: params.severity || '', status: params.status || '',
    scope: params.scope || 'all', from: '', to: '', sort: 'createdAt', order: 'desc', algo: 'merge', page: 1, pageSize: 12,
  };
  el.innerHTML = `<div class="page-head"><div><h2>Emergency management</h2>
      <p>All registered incidents. Exact IDs (e.g. EM-1005) use binary search on the BST index; text searches use linear search. Sorting uses the selected custom algorithm.</p></div>
      <div class="actions"><button class="btn btn-danger" data-new>${icon('plus', 'icon-sm')}Register Emergency</button></div></div>
    <div class="card">
      <div class="toolbar">
        <div class="input-wrap"><span class="lead">${icon('search', 'icon-sm')}</span>
          <input class="input with-icon" name="q" placeholder="Search ID, caller, phone, location, description" value="${esc(state.q)}"></div>
        <select class="select" name="type"><option value="">All types</option>${TYPES.map((t) => `<option ${t === state.type ? 'selected' : ''}>${t}</option>`).join('')}</select>
        <select class="select" name="severity"><option value="">All severities</option>${SEVERITIES.map((t) => `<option ${t === state.severity ? 'selected' : ''}>${t}</option>`).join('')}</select>
        <select class="select" name="status"><option value="">All statuses</option>${STATUSES.map((t) => `<option ${t === state.status ? 'selected' : ''}>${t}</option>`).join('')}</select>
        <input class="input" type="date" name="from" title="Registered from" style="width:150px">
        <input class="input" type="date" name="to" title="Registered to" style="width:150px">
        <select class="select" name="algo" title="Sorting algorithm">${SORT_ALGOS.map(([v, l]) => `<option value="${v}">${l}</option>`).join('')}</select>
        <button class="btn btn-sm btn-ghost" data-reset>${icon('x', 'icon-sm')}Reset</button>
      </div>
      <div class="segment-bar"><div class="segmented" data-scope>
        ${[['all', 'All'], ['open', 'Open'], ['pending', 'Pending'], ['active', 'Dispatched'], ['history', 'Closed']].map(([v, l]) => `<button data-v="${v}" class="${state.scope === v ? 'active' : ''}">${l}</button>`).join('')}
      </div></div>
      <div class="algo-note" id="algo"></div>
      <div id="table">${loadingHtml()}</div>
      <div id="pager"></div>
    </div>`;

  const tableEl = el.querySelector('#table');
  const load = async () => {
    try {
      const res = await api.get('/api/emergencies', {
        q: state.q, type: state.type, severity: state.severity, status: state.status, scope: state.scope,
        from: dayStart(state.from), to: dayEnd(state.to), sort: state.sort, order: state.order, algo: state.algo,
        page: state.page, pageSize: state.pageSize,
      });
      el.querySelector('#algo').innerHTML = algoNote(res);
      renderTable(tableEl, columns(), res.items, {
        sort: { field: state.sort, order: state.order },
        onSort: (f) => { state.order = state.sort === f && state.order === 'asc' ? 'desc' : 'asc'; state.sort = f; load(); },
        onRowClick: (r) => openEmergencyDetail(r.id, load),
      });
      renderPagination(el.querySelector('#pager'), { page: state.page, pageSize: state.pageSize, total: res.total }, (p) => { state.page = p; load(); });
    } catch (err) {
      tableEl.innerHTML = errorHtml(err);
    }
  };

  const tb = el.querySelector('.toolbar');
  tb.querySelector('[name=q]').addEventListener('input', debounce((e) => { state.q = e.target.value.trim(); state.page = 1; load(); }, 300));
  ['type', 'severity', 'status', 'algo', 'from', 'to'].forEach((n) => {
    tb.querySelector(`[name=${n}]`).addEventListener('change', (e) => { state[n] = e.target.value; state.page = 1; load(); });
  });
  tb.querySelector('[data-reset]').onclick = () => {
    Object.assign(state, { q: '', type: '', severity: '', status: '', from: '', to: '', page: 1, scope: 'all' });
    tb.querySelectorAll('input, select').forEach((i) => { i.value = i.name === 'algo' ? state.algo : ''; });
    el.querySelectorAll('[data-scope] button').forEach((b) => b.classList.toggle('active', b.dataset.v === 'all'));
    load();
  };
  el.querySelectorAll('[data-scope] button').forEach((b) => {
    b.onclick = () => {
      state.scope = b.dataset.v; state.page = 1;
      el.querySelectorAll('[data-scope] button').forEach((x) => x.classList.toggle('active', x === b));
      load();
    };
  });
  el.querySelector('[data-new]').onclick = () => openEmergencyForm(null, load);
  bindRowActions(tableEl, load);
  await load();
}

function columns() {
  return [
    { key: 'id', label: 'ID', sortable: true, render: (e) => `<span class="code-pill">${esc(e.code)}</span>` },
    { key: 'type', label: 'Type', sortable: true, render: (e) => `<div class="cell-flex">${typeIcon(e.type, true)}<span>${esc(e.type)}</span></div>` },
    { key: 'severity', label: 'Severity', sortable: true, render: (e) => severityBadge(e.severity) },
    { key: 'caller', label: 'Caller', render: (e) => `<div class="cell-main">${esc(e.callerName)} ${sampleBadge(e.sample)}</div><div class="cell-sub">${esc(e.callerPhone)}</div>` },
    { key: 'location', label: 'Location', sortable: true, render: (e) => `<div>${esc(e.locationName)}</div><div class="cell-sub">${esc(e.location)}</div>` },
    { key: 'peopleAffected', label: 'People', sortable: true, className: 'right', render: (e) => fmtNum(e.peopleAffected) },
    { key: 'status', label: 'Status', sortable: true, render: (e) => `${statusBadge(e.status)}${e.vehicleCode ? `<div class="cell-sub">${esc(e.vehicleCode)}</div>` : ''}` },
    { key: 'createdAt', label: 'Registered', sortable: true, render: (e) => `<div class="nowrap">${fmtDateTime(e.createdAt)}</div><div class="cell-sub">${timeAgo(e.createdAt)}</div>` },
    {
      key: 'actions', label: '', className: 'actions', render: (e) => `<div class="action-group">
        <button class="action-btn" title="View details" data-act="view" data-id="${e.id}">${icon('eye', 'icon-sm')}</button>
        ${e.status === 'Pending' ? `<a class="action-btn" title="Dispatch" href="#/dispatch?emergency=${e.id}">${icon('navigation', 'icon-sm')}</a>` : ''}
        ${e.status !== 'Completed' && e.status !== 'Cancelled' ? `<button class="action-btn" title="Edit" data-act="edit" data-id="${e.id}">${icon('pencil', 'icon-sm')}</button>` : ''}
        ${e.status === 'Assigned' || e.status === 'On The Way' ? '' : `<button class="action-btn danger" title="Delete" data-act="delete" data-id="${e.id}">${icon('trash-2', 'icon-sm')}</button>`}
      </div>`,
    },
  ];
}

// One delegated listener handles every row action button in the table.
export function bindRowActions(tableEl, reload) {
  tableEl.addEventListener('click', async (ev) => {
    const b = ev.target.closest('[data-act]');
    if (!b) return;
    ev.stopPropagation();
    const id = Number(b.dataset.id);
    if (b.dataset.act === 'view') openEmergencyDetail(id, reload);
    if (b.dataset.act === 'edit') {
      try { const { emergency } = await api.get(`/api/emergencies/${id}`); openEmergencyForm(emergency, reload); } catch (err) { toastError(err); }
    }
    if (b.dataset.act === 'delete') deleteEmergency(id, reload);
  });
}

export async function deleteEmergency(id, after) {
  const ok = await confirmDialog({
    title: 'Delete emergency record?',
    message: `EM-${id} will be removed from all lists. This action is recorded in the audit log and can be undone from the notification or Settings.`,
    confirmLabel: 'Delete record',
  });
  if (!ok) return;
  try {
    const res = await api.del(`/api/emergencies/${id}`);
    toastWithUndo('Emergency deleted', res.message, after);
    dataChanged();
    if (after) after();
  } catch (err) { toastError(err, 'Delete failed'); }
}

// ---------------------------------------------------------------- form
export async function openEmergencyForm(existing, onSaved) {
  await getNetwork();
  const isEdit = !!existing;
  const e = existing || { type: 'Medical', severity: 'High', peopleAffected: 1 };
  const locked = isEdit && e.status !== 'Pending';
  const body = document.createElement('form');
  body.noValidate = true;
  body.innerHTML = `
    ${locked ? `<div class="form-alert info mb-2">${icon('info', 'icon-sm')}<div>A unit is already dispatched, so type and location are locked. Severity and caller details can still be corrected.</div></div>` : ''}
    <div class="form-grid">
      ${field({ name: 'callerName', label: 'Caller name', required: true, value: e.callerName || '', placeholder: 'Full name of the caller' })}
      ${field({ name: 'callerPhone', label: 'Caller phone', required: true, value: e.callerPhone || '', placeholder: '0300-1234567' })}
      ${field({ name: 'type', label: 'Emergency type', required: true, value: e.type, options: TYPES, attrs: locked ? 'disabled' : '' })}
      ${field({ name: 'severity', label: 'Severity level', required: true, value: e.severity, options: SEVERITIES })}
      ${field({ name: 'location', label: 'Location (city network)', required: true, value: e.location || '', options: locationOptions(), attrs: locked ? 'disabled' : '' })}
      ${field({ name: 'peopleAffected', label: 'People affected', required: true, type: 'number', value: e.peopleAffected, attrs: 'min="1" max="10000"' })}
      ${field({ name: 'description', label: 'Description', required: true, type: 'textarea', value: e.description || '', placeholder: 'What is happening? Hazards, injuries, access notes...', full: true })}
    </div>
    ${isEdit ? '' : `<div class="hint tiny faint mt-2">${icon('info', 'icon-sm')} ID, registration time and status (Pending) are assigned automatically by the server.</div>`}`;
  const m = openModal({
    title: isEdit ? `Edit ${e.code}` : 'Register new emergency',
    subtitle: isEdit ? `Registered ${fmtDateTime(e.createdAt)} · ${esc(e.status)}` : 'The emergency enters the triage queues immediately after registration.',
    body, size: 'lg',
    footer: `<button class="btn btn-outline" data-close>Cancel</button><button class="btn btn-primary" data-save data-busy="${isEdit ? 'Saving...' : 'Registering...'}">${icon('check', 'icon-sm')}${isEdit ? 'Save changes' : 'Register emergency'}</button>`,
  });
  const save = async () => {
    clearErrors(body);
    const missing = requireFields(body, ['callerName', 'callerPhone', 'description', ...(locked ? [] : ['location'])],
      { callerName: 'Caller name', callerPhone: 'Caller phone', description: 'Description', location: 'Location' });
    if (missing) return showErrors(body, missing);
    const data = formData(body);
    data.peopleAffected = Number(data.peopleAffected);
    if (locked) { delete data.type; delete data.location; }
    await withBusy(m.el.querySelector('[data-save]'), async () => {
      try {
        const res = isEdit ? await api.put(`/api/emergencies/${e.id}`, data) : await api.post('/api/emergencies', data);
        m.close();
        if (isEdit) toast('success', 'Emergency updated', `${res.emergency.code} saved.`);
        else toastWithUndo('Emergency registered', `${res.emergency.code} added to the triage queue.`, onSaved);
        dataChanged();
        if (onSaved) onSaved(res.emergency);
      } catch (err) { showErrors(body, err); }
    });
  };
  m.el.querySelector('[data-save]').onclick = save;
  body.addEventListener('submit', (ev) => { ev.preventDefault(); save(); });
}

// ---------------------------------------------------------------- detail
export async function openEmergencyDetail(id, onChanged) {
  const m = openModal({ title: `Emergency EM-${id}`, body: loadingHtml(), size: 'lg' });
  try {
    const { emergency: e, dispatches, timeline, lookup } = await api.get(`/api/emergencies/${id}`);
    m.el.querySelector('.modal-header h3').textContent = `Emergency ${e.code}`;
    m.el.querySelector('.modal-header div').insertAdjacentHTML('beforeend', `<p>${esc(e.type)} · registered ${fmtDateTime(e.createdAt)} by ${esc(e.createdBy || 'system')} ${e.sample ? '· sample record' : ''}</p>`);
    m.body.innerHTML = `
      <div class="row wrap" style="gap:8px;margin-bottom:16px">${statusBadge(e.status)}${severityBadge(e.severity)}${sampleBadge(e.sample)}</div>
      <div class="detail-grid">
        <div class="detail-item"><div class="k">Caller</div><div class="v">${esc(e.callerName)}</div></div>
        <div class="detail-item"><div class="k">Phone</div><div class="v">${esc(e.callerPhone)}</div></div>
        <div class="detail-item"><div class="k">People affected</div><div class="v">${fmtNum(e.peopleAffected)}</div></div>
        <div class="detail-item"><div class="k">Location</div><div class="v">${esc(e.locationName)} <span class="faint">(${esc(e.location)})</span></div></div>
        <div class="detail-item"><div class="k">Assigned vehicle</div><div class="v">${esc(e.vehicleCode || '-')}</div></div>
        <div class="detail-item"><div class="k">Destination hospital</div><div class="v">${esc(e.hospitalName || '-')}</div></div>
        <div class="detail-item"><div class="k">Last updated</div><div class="v">${fmtDateTime(e.updatedAt)}</div></div>
        <div class="detail-item"><div class="k">Closed</div><div class="v">${e.completedAt ? fmtDateTime(e.completedAt) : '-'}</div></div>
        <div class="detail-item"><div class="k">Handling time</div><div class="v">${e.completedAt ? fmtDuration(e.completedAt - e.createdAt) : '-'}</div></div>
      </div>
      <div class="section-title">Description</div><p style="color:var(--text-2)">${esc(e.description)}</p>
      ${e.closeReason ? `<div class="form-alert warn mt-2">${icon('info', 'icon-sm')}<div>Closure reason: ${esc(e.closeReason)}</div></div>` : ''}
      <div class="section-title">Dispatch records</div>
      ${dispatches.length ? `<div class="table-wrap"><table class="data-table"><thead><tr><th>Dispatch</th><th>Unit</th><th>Route</th><th>Hospital</th><th>Status</th><th>Assigned</th></tr></thead><tbody>
        ${dispatches.map((d) => `<tr><td><span class="code-pill">${esc(d.code)}</span></td><td>${esc(d.vehicle ? d.vehicle.code : '-')}</td>
        <td class="small">${esc(d.sceneRoute.path.join(' → '))}<div class="cell-sub">${fmtNum(d.sceneRoute.distanceKm, 1)} km · ~${fmtNum(d.sceneRoute.etaMinutes, 0)} min (simulated)</div></td>
        <td>${esc(d.hospital ? d.hospital.name : '-')}</td><td>${statusBadge(d.status)}</td><td class="nowrap small">${fmtDateTime(d.assignedAt)}</td></tr>`).join('')}</tbody></table></div>`
        : '<p class="muted small">No dispatch has been made for this emergency yet.</p>'}
      <div class="grid grid-2 mt-2">
        <div><div class="section-title">Activity timeline</div>
          ${timeline.length ? `<ul class="timeline">${timeline.map((t) => `<li><div class="small" style="color:var(--text-2)">${esc(t.summary)}</div><div class="t">${esc(t.actor)} · ${fmtDateTime(t.timestamp)}</div></li>`).join('')}</ul>` : '<p class="muted small">No recorded actions.</p>'}</div>
        <div><div class="section-title">Data structure lookup</div>
          <div class="dsa-mini"><div>${icon('hash', 'icon-sm')} Hash table bucket <b>#${lookup.hashTableBucket}</b> (O(1) average lookup)</div>
          <div>${icon('binary', 'icon-sm')} Binary search on BST inorder IDs: index <b>${lookup.binarySearchIndex}</b>, <b>${lookup.binarySearchComparisons}</b> comparison(s)</div></div></div>
      </div>`;
    const canEdit = e.status !== 'Completed' && e.status !== 'Cancelled';
    const canDelete = e.status !== 'Assigned' && e.status !== 'On The Way';
    m.footer.innerHTML = `${canDelete ? `<button class="btn btn-ghost" data-del style="margin-right:auto;color:#fca5a5">${icon('trash-2', 'icon-sm')}Delete</button>` : ''}
      ${e.status === 'Pending' ? `<button class="btn btn-outline" data-cancel>${icon('ban', 'icon-sm')}Cancel emergency</button>` : ''}
      ${canEdit ? `<button class="btn btn-outline" data-edit>${icon('pencil', 'icon-sm')}Edit</button>` : ''}
      ${e.status === 'Pending' ? `<a class="btn btn-primary" href="#/dispatch?emergency=${e.id}" data-close>${icon('navigation', 'icon-sm')}Dispatch unit</a>` : '<button class="btn btn-primary" data-close>Close</button>'}`;
    const edit = m.footer.querySelector('[data-edit]');
    if (edit) edit.onclick = () => { m.close(); openEmergencyForm(e, onChanged); };
    const del = m.footer.querySelector('[data-del]');
    if (del) del.onclick = () => { m.close(); deleteEmergency(e.id, onChanged); };
    const cancel = m.footer.querySelector('[data-cancel]');
    if (cancel) cancel.onclick = async () => {
      const r = await confirmDialog({
        title: `Cancel ${e.code}?`, message: 'The emergency will be closed without dispatching a unit and moved to history.', confirmLabel: 'Cancel emergency',
        extraHtml: `<div class="field mt-2"><label>Reason</label><input class="input" name="reason" maxlength="300" placeholder="e.g. Duplicate call, caller cancelled"></div>`,
      });
      if (!r) return;
      try {
        await api.put(`/api/emergencies/${e.id}`, { status: 'Cancelled', closeReason: r.reason || 'Cancelled by operator' });
        toast('success', 'Emergency cancelled', `${e.code} moved to history.`);
        m.close(); dataChanged(); if (onChanged) onChanged();
      } catch (err) { toastError(err); }
    };
  } catch (err) {
    m.body.innerHTML = errorHtml(err);
  }
}

export default { id: 'emergencies', title: 'Emergencies', subtitle: 'Register and manage emergency incidents', icon: 'siren', badge: true, render };
