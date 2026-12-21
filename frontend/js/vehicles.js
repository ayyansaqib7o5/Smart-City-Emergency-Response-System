// Vehicle Management - ambulances, fire trucks and police vehicles (polymorphic ResponseVehicle on the backend).
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtDateTime, fmtNum, statusBadge, typeIcon, sampleBadge, renderTable, renderPagination, algoNote, SORT_ALGOS,
  debounce, loadingHtml, errorHtml, emptyHtml, openModal, confirmDialog, field, formData, showErrors, clearErrors,
  withBusy, toast, toastError, requireFields,
} from './components.js';
import { locationOptions, getNetwork, dataChanged } from './store.js';
import { toastWithUndo } from './undo.js';

const TYPES = ['Ambulance', 'Fire Truck', 'Police Vehicle'];
const STATUSES = ['Available', 'Dispatched', 'Maintenance'];

async function render(el, params) {
  await getNetwork();
  const state = { q: params.q || '', type: params.type || '', status: params.status || '', sort: 'code', order: 'asc', algo: 'merge', page: 1, pageSize: 12 };
  el.innerHTML = `<div class="page-head"><div><h2>Vehicle management</h2>
      <p>Vehicles are stored in a self-balancing AVL tree keyed by ID. Each type is a subclass of <code>ResponseVehicle</code> with its own capabilities and simulated speed.</p></div>
      <div class="actions"><button class="btn btn-outline" data-rotation>${icon('refresh-cw', 'icon-sm')}Round-robin rotation</button>
      <button class="btn btn-primary" data-new>${icon('plus', 'icon-sm')}Add Vehicle</button></div></div>
    <div class="grid grid-4 mb-3" id="kpis"></div>
    <div class="card">
      <div class="toolbar">
        <div class="input-wrap"><span class="lead">${icon('search', 'icon-sm')}</span>
          <input class="input with-icon" name="q" placeholder="Search number, name, station, operator" value="${esc(state.q)}"></div>
        <select class="select" name="type"><option value="">All types</option>${TYPES.map((t) => `<option ${t === state.type ? 'selected' : ''}>${t}</option>`).join('')}</select>
        <select class="select" name="status"><option value="">All statuses</option>${STATUSES.map((t) => `<option ${t === state.status ? 'selected' : ''}>${t}</option>`).join('')}</select>
        <select class="select" name="algo" title="Sorting algorithm">${SORT_ALGOS.map(([v, l]) => `<option value="${v}">${l}</option>`).join('')}</select>
      </div>
      <div class="algo-note" id="algo"></div>
      <div id="table">${loadingHtml()}</div>
      <div id="pager"></div>
    </div>`;
  const tableEl = el.querySelector('#table');

  const load = async () => {
    try {
      const res = await api.get('/api/vehicles', { q: state.q, type: state.type, status: state.status, sort: state.sort, order: state.order, algo: state.algo, page: state.page, pageSize: state.pageSize });
      const c = res.counts;
      const total = c.Available + c.Dispatched + c.Maintenance;
      el.querySelector('#kpis').innerHTML = [
        ['Total fleet', total, 'truck', ''], ['Available', c.Available, 'circle-check', 'green'],
        ['Dispatched', c.Dispatched, 'navigation', 'red'], ['Maintenance', c.Maintenance, 'construction', 'amber'],
      ].map(([l, v, i, cls]) => `<div class="card kpi ${cls}"><div class="kpi-icon">${icon(i)}</div><div><div class="kpi-value">${v}</div><div class="kpi-label">${l}</div></div></div>`).join('');
      el.querySelector('#algo').innerHTML = algoNote(res);
      renderTable(tableEl, columns(), res.items, {
        sort: { field: state.sort, order: state.order },
        onSort: (f) => { state.order = state.sort === f && state.order === 'asc' ? 'desc' : 'asc'; state.sort = f; load(); },
        onRowClick: (v) => openVehicleDetail(v.id, load),
        empty: emptyHtml('No vehicles found', 'Adjust the filters or add a new vehicle.', 'truck'),
      });
      renderPagination(el.querySelector('#pager'), { page: state.page, pageSize: state.pageSize, total: res.total }, (p) => { state.page = p; load(); });
    } catch (err) { tableEl.innerHTML = errorHtml(err); }
  };

  const tb = el.querySelector('.toolbar');
  tb.querySelector('[name=q]').addEventListener('input', debounce((e) => { state.q = e.target.value.trim(); state.page = 1; load(); }, 300));
  ['type', 'status', 'algo'].forEach((n) => tb.querySelector(`[name=${n}]`).addEventListener('change', (e) => { state[n] = e.target.value; state.page = 1; load(); }));
  el.querySelector('[data-new]').onclick = () => openVehicleForm(null, load);
  el.querySelector('[data-rotation]').onclick = openRotation;
  tableEl.addEventListener('click', async (ev) => {
    const b = ev.target.closest('[data-act]');
    if (!b) return;
    const id = Number(b.dataset.id);
    if (b.dataset.act === 'view') openVehicleDetail(id, load);
    if (b.dataset.act === 'edit') {
      try { const { vehicle } = await api.get(`/api/vehicles/${id}`); openVehicleForm(vehicle, load); } catch (err) { toastError(err); }
    }
    if (b.dataset.act === 'delete') deleteVehicle(id, b.dataset.code, load);
  });
  await load();
}

function columns() {
  return [
    { key: 'code', label: 'Vehicle', sortable: true, render: (v) => `<div class="cell-flex">${typeIcon(v.type, true)}<div><div class="cell-main">${esc(v.code)} ${sampleBadge(v.sample)}</div><div class="cell-sub">${esc(v.name)}</div></div></div>` },
    { key: 'type', label: 'Type', sortable: true, render: (v) => esc(v.type) },
    { key: 'status', label: 'Status', sortable: true, render: (v) => statusBadge(v.status) },
    { key: 'location', label: 'Current location', sortable: true, render: (v) => `<div>${esc(v.locationName)}</div><div class="cell-sub">${esc(v.location)}</div>` },
    { key: 'station', label: 'Station', render: (v) => esc(v.station) },
    { key: 'capabilities', label: 'Capabilities', render: (v) => `<span class="small muted">${esc(v.capabilities)}</span>` },
    { key: 'operator', label: 'Operator', render: (v) => `${esc(v.operatorName || '-')}<div class="cell-sub">${esc(v.operatorContact || '')}</div>` },
    {
      key: 'actions', label: '', className: 'actions', render: (v) => `<div class="action-group">
        <button class="action-btn" title="View" data-act="view" data-id="${v.id}">${icon('eye', 'icon-sm')}</button>
        <button class="action-btn" title="Edit" data-act="edit" data-id="${v.id}">${icon('pencil', 'icon-sm')}</button>
        ${v.status === 'Dispatched' ? '' : `<button class="action-btn danger" title="Delete" data-act="delete" data-id="${v.id}" data-code="${esc(v.code)}">${icon('trash-2', 'icon-sm')}</button>`}
      </div>`,
    },
  ];
}

function extraFields(type, extra = {}) {
  if (type === 'Ambulance') return field({ name: 'lifeSupport', label: 'Life support level', value: extra.lifeSupport || 'Basic', options: ['Basic', 'Advanced'] });
  if (type === 'Fire Truck') return field({ name: 'waterCapacityLitres', label: 'Water tank (litres)', type: 'number', value: extra.waterCapacityLitres || 4000, attrs: 'min="500" max="50000"' });
  return field({ name: 'unitType', label: 'Unit type', value: extra.unitType || 'Patrol', options: ['Patrol', 'Rapid Response'] });
}

export async function openVehicleForm(existing, onSaved) {
  await getNetwork();
  const isEdit = !!existing;
  const v = existing || { type: 'Ambulance', status: 'Available', capacity: 2, extra: {} };
  const statusOpts = isEdit && v.status === 'Dispatched' ? ['Dispatched'] : ['Available', 'Maintenance'];
  const body = document.createElement('form');
  body.noValidate = true;
  body.innerHTML = `<div class="form-grid">
      ${field({ name: 'type', label: 'Vehicle type', required: true, value: v.type, options: TYPES, attrs: isEdit ? 'disabled' : '', hint: isEdit ? 'Type cannot be changed after creation.' : '' })}
      ${field({ name: 'code', label: 'Vehicle number', required: true, value: v.code || '', placeholder: 'e.g. AMB-107' })}
      ${field({ name: 'name', label: 'Vehicle name', required: true, value: v.name || '', placeholder: 'e.g. Rescue Unit 7' })}
      ${field({ name: 'station', label: 'Assigned station', required: true, value: v.station || '', placeholder: 'e.g. G-9 Rescue Station' })}
      ${field({ name: 'location', label: 'Current location', required: true, value: v.location || '', options: locationOptions(), attrs: v.status === 'Dispatched' ? 'disabled' : '' })}
      ${field({ name: 'status', label: 'Availability', required: true, value: v.status, options: statusOpts, attrs: v.status === 'Dispatched' ? 'disabled' : '', hint: v.status === 'Dispatched' ? 'Managed by the dispatch workflow.' : '' })}
      ${field({ name: 'capacity', label: 'Capacity (patients / crew)', required: true, type: 'number', value: v.capacity, attrs: 'min="1" max="60"' })}
      <div data-extra>${extraFields(v.type, v.extra)}</div>
      ${field({ name: 'operatorName', label: 'Operator / driver', value: v.operatorName || '', placeholder: 'Optional' })}
      ${field({ name: 'operatorContact', label: 'Operator contact', value: v.operatorContact || '', placeholder: 'Optional' })}
    </div>`;
  if (!isEdit) {
    body.querySelector('[name=type]').addEventListener('change', (e) => { body.querySelector('[data-extra]').innerHTML = extraFields(e.target.value); });
  }
  const m = openModal({
    title: isEdit ? `Edit ${v.code}` : 'Add vehicle', subtitle: isEdit ? esc(v.type) : 'Register a new response unit in the fleet.', body, size: 'lg',
    footer: `<button class="btn btn-outline" data-close>Cancel</button><button class="btn btn-primary" data-save data-busy="Saving...">${icon('check', 'icon-sm')}${isEdit ? 'Save changes' : 'Add vehicle'}</button>`,
  });
  const save = async () => {
    clearErrors(body);
    const missing = requireFields(body, ['code', 'name', 'station', ...(v.status === 'Dispatched' ? [] : ['location'])],
      { code: 'Vehicle number', name: 'Vehicle name', station: 'Assigned station', location: 'Current location' });
    if (missing) return showErrors(body, missing);
    const d = formData(body);
    const type = isEdit ? v.type : d.type;
    const payload = {
      code: d.code, name: d.name, station: d.station, capacity: Number(d.capacity),
      operatorName: d.operatorName || '', operatorContact: d.operatorContact || '', extra: {},
    };
    if (!isEdit) payload.type = type;
    if (v.status !== 'Dispatched') { payload.location = d.location; payload.status = d.status; }
    if (type === 'Ambulance') payload.extra.lifeSupport = d.lifeSupport;
    else if (type === 'Fire Truck') payload.extra.waterCapacityLitres = Number(d.waterCapacityLitres);
    else payload.extra.unitType = d.unitType;
    await withBusy(m.el.querySelector('[data-save]'), async () => {
      try {
        const res = isEdit ? await api.put(`/api/vehicles/${v.id}`, payload) : await api.post('/api/vehicles', payload);
        m.close();
        if (isEdit) toast('success', 'Vehicle updated', `${res.vehicle.code} saved.`);
        else toastWithUndo('Vehicle added', `${res.vehicle.code} joined the fleet.`, onSaved);
        dataChanged();
        if (onSaved) onSaved();
      } catch (err) {
        // extra.* errors are reported under the plain field name
        showErrors(body, err);
      }
    });
  };
  m.el.querySelector('[data-save]').onclick = save;
  body.addEventListener('submit', (ev) => { ev.preventDefault(); save(); });
}

async function deleteVehicle(id, code, after) {
  const ok = await confirmDialog({ title: `Delete ${esc(code)}?`, message: 'The vehicle is removed from the fleet and from the round-robin rotation. You can undo this action.', confirmLabel: 'Delete vehicle' });
  if (!ok) return;
  try {
    const res = await api.del(`/api/vehicles/${id}`);
    toastWithUndo('Vehicle deleted', res.message, after);
    dataChanged(); after();
  } catch (err) { toastError(err, 'Delete failed'); }
}

export async function openVehicleDetail(id, onChanged) {
  const m = openModal({ title: 'Vehicle', body: loadingHtml(), size: 'lg' });
  try {
    const { vehicle: v, assignmentHistory, avl } = await api.get(`/api/vehicles/${id}`);
    m.el.querySelector('.modal-header h3').textContent = `${v.code} · ${v.name}`;
    m.body.innerHTML = `
      <div class="row wrap" style="gap:8px;margin-bottom:16px">${typeIcon(v.type)}${statusBadge(v.status)}${sampleBadge(v.sample)}<span class="badge badge-gray">${esc(v.type)}</span></div>
      <div class="detail-grid">
        <div class="detail-item"><div class="k">Station</div><div class="v">${esc(v.station)}</div></div>
        <div class="detail-item"><div class="k">Current location</div><div class="v">${esc(v.locationName)} <span class="faint">(${esc(v.location)})</span></div></div>
        <div class="detail-item"><div class="k">Capacity</div><div class="v">${v.capacity}</div></div>
        <div class="detail-item"><div class="k">Capabilities</div><div class="v">${esc(v.capabilities)}</div></div>
        <div class="detail-item"><div class="k">Simulated speed</div><div class="v">${fmtNum(v.simulatedSpeedKmh)} km/h</div></div>
        <div class="detail-item"><div class="k">Operator</div><div class="v">${esc(v.operatorName || '-')} ${v.operatorContact ? `<span class="faint">${esc(v.operatorContact)}</span>` : ''}</div></div>
      </div>
      <div class="dsa-mini mt-2"><div>${icon('git-fork', 'icon-sm')} AVL tree node: balance factor <b>${avl.balanceFactor}</b>, tree height <b>${avl.treeHeight}</b> (O(log n) lookup)</div></div>
      <div class="section-title">Assignment history</div>
      ${assignmentHistory.length ? `<div class="table-wrap"><table class="data-table"><thead><tr><th>Dispatch</th><th>Emergency</th><th>Route</th><th>Status</th><th>Assigned</th></tr></thead><tbody>
        ${assignmentHistory.map((d) => `<tr><td><span class="code-pill">${esc(d.code)}</span></td><td>${esc(d.emergency ? d.emergency.code : '-')} <span class="cell-sub">${esc(d.emergency ? d.emergency.locationName : '')}</span></td>
          <td class="small">${fmtNum(d.sceneRoute.distanceKm, 1)} km</td><td>${statusBadge(d.status)}</td><td class="small nowrap">${fmtDateTime(d.assignedAt)}</td></tr>`).join('')}</tbody></table></div>`
        : '<p class="muted small">This vehicle has not been dispatched yet.</p>'}`;
    m.footer.innerHTML = `<button class="btn btn-outline" data-close>Close</button><button class="btn btn-primary" data-edit>${icon('pencil', 'icon-sm')}Edit</button>`;
    m.footer.querySelector('[data-edit]').onclick = () => { m.close(); openVehicleForm(v, onChanged); };
  } catch (err) { m.body.innerHTML = errorHtml(err); }
}

async function openRotation() {
  const m = openModal({ title: 'Round-robin rotation (circular queues)', subtitle: 'When several units are equally close, the unit nearest the front of its type\'s circular queue is preferred; after dispatch it rotates to the rear.', body: loadingHtml(), size: 'lg' });
  try {
    const r = await api.get('/api/vehicles/rotation');
    m.body.innerHTML = TYPES.map((t) => {
      const q = r[t];
      return `<div class="section-title">${typeIcon(t, true)} ${esc(t)} <span class="faint tiny">capacity ${q.capacity} · front index ${q.frontIndex} · rear index ${q.rearIndex}</span></div>
        <div class="rotation-row">${q.order.length ? q.order.map((o, i) => `<div class="rot-cell ${o.status.toLowerCase()}">${i === 0 ? '<span class="rot-tag">front</span>' : ''}${i === q.order.length - 1 ? '<span class="rot-tag rear">rear</span>' : ''}<b>${esc(o.code)}</b><span class="tiny">${esc(o.status)}</span></div>`).join(`<span class="route-arrow">${icon('chevron-right', 'icon-xs')}</span>`) : '<span class="muted small">No vehicles of this type.</span>'}</div>`;
    }).join('');
  } catch (err) { m.body.innerHTML = errorHtml(err); }
}

export default { id: 'vehicles', title: 'Vehicles', subtitle: 'Response fleet management', icon: 'truck', render };
