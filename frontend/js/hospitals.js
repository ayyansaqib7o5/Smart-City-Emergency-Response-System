// Hospital Management - fictional hospitals with bed capacity used for ambulance destinations.
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtDateTime, fmtNum, statusBadge, sampleBadge, debounce, loadingHtml, errorHtml, emptyHtml, openModal,
  confirmDialog, field, formData, showErrors, clearErrors, withBusy, toast, toastError, requireFields, algoNote, SORT_ALGOS,
} from './components.js';
import { locationOptions, getNetwork, dataChanged } from './store.js';
import { toastWithUndo } from './undo.js';

const AVAIL_CLASS = { Available: 'green', Limited: 'amber', Full: 'red', Closed: 'gray' };

async function render(el, params) {
  await getNetwork();
  const state = { q: params.q || '', availability: '', sort: 'name', order: 'asc', algo: 'quick', source: 'all' };
  el.innerHTML = `<div class="page-head"><div><h2>Hospital management</h2>
      <p>Fictional hospitals placed on the simulated city network. Hospitals are stored in a hash table; ambulances are routed to the nearest one with free beds.</p></div>
      <div class="actions"><button class="btn btn-primary" data-new>${icon('plus', 'icon-sm')}Add Hospital</button></div></div>
    <div class="grid grid-4 mb-3" id="kpis"></div>
    <div class="card">
      <div class="toolbar">
        <div class="input-wrap"><span class="lead">${icon('search', 'icon-sm')}</span><input class="input with-icon" name="q" placeholder="Search name, location, specialty" value="${esc(state.q)}"></div>
        <select class="select" name="availability"><option value="">All availability</option>${Object.keys(AVAIL_CLASS).map((a) => `<option>${a}</option>`).join('')}</select>
        <select class="select" name="sort"><option value="name">Sort: Name</option><option value="availableCapacity">Sort: Free beds</option><option value="totalCapacity">Sort: Total beds</option><option value="occupancy">Sort: Occupancy</option><option value="location">Sort: Location</option></select>
        <select class="select" name="order"><option value="asc">Ascending</option><option value="desc">Descending</option></select>
        <select class="select" name="algo">${SORT_ALGOS.map(([v, l]) => `<option value="${v}" ${v === state.algo ? 'selected' : ''}>${l}</option>`).join('')}</select>
      </div>
      <div class="algo-note" id="algo"></div>
      <div id="list">${loadingHtml()}</div>
    </div>`;
  const listEl = el.querySelector('#list');

  const load = async () => {
    try {
      const res = await api.get('/api/hospitals', { q: state.q, availability: state.availability, sort: state.sort, order: state.order, algo: state.algo, pageSize: 0 });
      el.querySelector('#algo').innerHTML = algoNote(res);
      const all = res.items;
      const open = all.filter((h) => h.status === 'Operational');
      const free = open.reduce((s, h) => s + h.availableCapacity, 0);
      const total = open.reduce((s, h) => s + h.totalCapacity, 0);
      el.querySelector('#kpis').innerHTML = [
        ['Hospitals listed', all.length, 'hospital', ''], ['Operational', open.length, 'circle-check', 'green'],
        ['Free beds (operational)', fmtNum(free), 'bed', 'sky'], ['Network occupancy', total ? `${Math.round(((total - free) / total) * 100)}%` : '-', 'activity', 'amber'],
      ].map(([l, v, i, cls]) => `<div class="card kpi ${cls}"><div class="kpi-icon">${icon(i)}</div><div><div class="kpi-value">${v}</div><div class="kpi-label">${l}</div></div></div>`).join('');
      if (!all.length) { listEl.innerHTML = emptyHtml('No hospitals found', 'Adjust the search or add a hospital.', 'hospital'); return; }
      listEl.innerHTML = `<div class="hospital-grid">${all.map(card).join('')}</div>`;
    } catch (err) { listEl.innerHTML = errorHtml(err); }
  };

  const tb = el.querySelector('.toolbar');
  tb.querySelector('[name=q]').addEventListener('input', debounce((e) => { state.q = e.target.value.trim(); load(); }, 300));
  ['availability', 'sort', 'order', 'algo'].forEach((n) => tb.querySelector(`[name=${n}]`).addEventListener('change', (e) => { state[n] = e.target.value; load(); }));
  el.querySelector('[data-new]').onclick = () => openHospitalForm(null, load);
  listEl.addEventListener('click', async (ev) => {
    const b = ev.target.closest('[data-act]');
    const cardEl = ev.target.closest('.hospital-card');
    if (!cardEl) return;
    const id = Number(cardEl.dataset.id);
    const act = b ? b.dataset.act : 'view';
    if (act === 'view') openHospitalDetail(id, load);
    if (act === 'capacity' || act === 'edit') {
      try {
        const { hospital } = await api.get(`/api/hospitals/${id}`);
        if (act === 'capacity') openCapacity(hospital, load); else openHospitalForm(hospital, load);
      } catch (err) { toastError(err); }
    }
    if (act === 'delete') deleteHospital(id, cardEl.dataset.name, load);
  });
  await load();
}

function card(h) {
  const cls = AVAIL_CLASS[h.availability] || 'gray';
  const occ = h.occupancyPercent;
  return `<div class="hospital-card" data-id="${h.id}" data-name="${esc(h.name)}" tabindex="0">
    <div class="hc-head"><div class="hc-icon">${icon('hospital')}</div>
      <div class="hc-title"><b>${esc(h.name)}</b><span class="small muted">${esc(h.code)} · ${esc(h.locationName)}</span></div>
      <span class="badge badge-${cls}">${esc(h.availability)}</span></div>
    <div class="hc-cap"><div class="hc-cap-num"><span>${h.availableCapacity}</span> / ${h.totalCapacity} beds free</div>
      <div class="bar"><span class="bar-fill ${occ >= 100 ? 'red' : occ >= 80 ? 'amber' : 'green'}" style="width:${Math.min(100, occ)}%"></span></div>
      <div class="tiny faint">${fmtNum(occ, 0)}% occupied</div></div>
    <div class="hc-tags">${(h.specialties || []).slice(0, 4).map((s) => `<span class="tag">${esc(s)}</span>`).join('')}${(h.specialties || []).length > 4 ? `<span class="tag">+${h.specialties.length - 4}</span>` : ''}</div>
    <div class="hc-foot"><span class="small muted">${icon('phone', 'icon-xs')} ${esc(h.contact)}</span>${sampleBadge(h.sample)}
      <div class="action-group" style="margin-left:auto">
        <button class="action-btn" title="Update capacity" data-act="capacity">${icon('bed', 'icon-sm')}</button>
        <button class="action-btn" title="Edit" data-act="edit">${icon('pencil', 'icon-sm')}</button>
        <button class="action-btn danger" title="Delete" data-act="delete">${icon('trash-2', 'icon-sm')}</button></div></div>
  </div>`;
}

export async function openHospitalForm(existing, onSaved) {
  await getNetwork();
  const isEdit = !!existing;
  const h = existing || { status: 'Operational', totalCapacity: 100, availableCapacity: 50, specialties: [] };
  const body = document.createElement('form');
  body.noValidate = true;
  body.innerHTML = `<div class="form-grid">
      ${field({ name: 'name', label: 'Hospital name', required: true, value: h.name || '', placeholder: 'e.g. Northgate General Hospital', full: true })}
      ${field({ name: 'location', label: 'Location', required: true, value: h.location || '', options: locationOptions() })}
      ${field({ name: 'contact', label: 'Contact number', required: true, value: h.contact || '', placeholder: '051-0000000' })}
      ${field({ name: 'totalCapacity', label: 'Total beds', required: true, type: 'number', value: h.totalCapacity, attrs: 'min="1" max="5000"' })}
      ${field({ name: 'availableCapacity', label: 'Available beds', required: true, type: 'number', value: h.availableCapacity, attrs: 'min="0" max="5000"' })}
      ${field({ name: 'status', label: 'Status', required: true, value: h.status, options: ['Operational', 'Closed'] })}
      ${field({ name: 'specialties', label: 'Specialties', value: (h.specialties || []).join(', '), placeholder: 'Trauma, Cardiology, Burns', hint: 'Comma separated, up to 12.' })}
    </div>`;
  const m = openModal({
    title: isEdit ? `Edit ${h.name}` : 'Add hospital', subtitle: 'Use fictional data only. This is an academic simulation.', body, size: 'lg',
    footer: `<button class="btn btn-outline" data-close>Cancel</button><button class="btn btn-primary" data-save data-busy="Saving...">${icon('check', 'icon-sm')}${isEdit ? 'Save changes' : 'Add hospital'}</button>`,
  });
  const save = async () => {
    clearErrors(body);
    const missing = requireFields(body, ['name', 'location', 'contact'], { name: 'Hospital name', location: 'Location', contact: 'Contact number' });
    if (missing) return showErrors(body, missing);
    const d = formData(body);
    const payload = {
      name: d.name, location: d.location, contact: d.contact, status: d.status,
      totalCapacity: Number(d.totalCapacity), availableCapacity: Number(d.availableCapacity),
      specialties: (d.specialties || '').split(',').map((s) => s.trim()).filter(Boolean),
    };
    await withBusy(m.el.querySelector('[data-save]'), async () => {
      try {
        const res = isEdit ? await api.put(`/api/hospitals/${h.id}`, payload) : await api.post('/api/hospitals', payload);
        m.close();
        if (isEdit) toast('success', 'Hospital updated', `${res.hospital.name} saved.`);
        else toastWithUndo('Hospital added', `${res.hospital.name} is now on the network.`, onSaved);
        dataChanged(); if (onSaved) onSaved();
      } catch (err) { showErrors(body, err); }
    });
  };
  m.el.querySelector('[data-save]').onclick = save;
  body.addEventListener('submit', (ev) => { ev.preventDefault(); save(); });
}

function openCapacity(h, after) {
  const body = document.createElement('form');
  body.noValidate = true;
  body.innerHTML = `<p class="muted small">Total beds: <b>${h.totalCapacity}</b>. Currently available: <b>${h.availableCapacity}</b>.</p>
    ${field({ name: 'availableCapacity', label: 'Available beds', required: true, type: 'number', value: h.availableCapacity, attrs: `min="0" max="${h.totalCapacity}"` })}
    <input type="range" min="0" max="${h.totalCapacity}" value="${h.availableCapacity}" class="range mt-2" data-range>`;
  const m = openModal({
    title: `Update capacity · ${h.name}`, body, size: 'sm',
    footer: `<button class="btn btn-outline" data-close>Cancel</button><button class="btn btn-primary" data-save data-busy="Saving...">Save</button>`,
  });
  const num = body.querySelector('[name=availableCapacity]');
  const range = body.querySelector('[data-range]');
  range.addEventListener('input', () => { num.value = range.value; });
  num.addEventListener('input', () => { range.value = num.value; });
  const save = async () => {
    clearErrors(body);
    await withBusy(m.el.querySelector('[data-save]'), async () => {
      try {
        await api.put(`/api/hospitals/${h.id}/capacity`, { availableCapacity: Number(num.value) });
        m.close(); toast('success', 'Capacity updated', `${h.name}: ${num.value} of ${h.totalCapacity} beds free.`);
        dataChanged(); after();
      } catch (err) { showErrors(body, err); }
    });
  };
  m.el.querySelector('[data-save]').onclick = save;
  body.addEventListener('submit', (ev) => { ev.preventDefault(); save(); });
}

async function deleteHospital(id, name, after) {
  const ok = await confirmDialog({ title: `Delete ${esc(name)}?`, message: 'The hospital is removed from the network and will no longer receive patients. You can undo this action.', confirmLabel: 'Delete hospital' });
  if (!ok) return;
  try {
    const res = await api.del(`/api/hospitals/${id}`);
    toastWithUndo('Hospital deleted', res.message, after);
    dataChanged(); after();
  } catch (err) { toastError(err, 'Delete failed'); }
}

async function openHospitalDetail(id, onChanged) {
  const m = openModal({ title: 'Hospital', body: loadingHtml(), size: 'lg' });
  try {
    const { hospital: h, dispatches } = await api.get(`/api/hospitals/${id}`);
    m.el.querySelector('.modal-header h3').textContent = h.name;
    m.body.innerHTML = `
      <div class="row wrap" style="gap:8px;margin-bottom:16px"><span class="badge badge-${AVAIL_CLASS[h.availability] || 'gray'}">${esc(h.availability)}</span>${statusBadge(h.status)}${sampleBadge(h.sample)}</div>
      <div class="detail-grid">
        <div class="detail-item"><div class="k">Code</div><div class="v">${esc(h.code)}</div></div>
        <div class="detail-item"><div class="k">Location</div><div class="v">${esc(h.locationName)} <span class="faint">(${esc(h.location)})</span></div></div>
        <div class="detail-item"><div class="k">Contact</div><div class="v">${esc(h.contact)}</div></div>
        <div class="detail-item"><div class="k">Beds</div><div class="v">${h.availableCapacity} free of ${h.totalCapacity}</div></div>
        <div class="detail-item"><div class="k">Occupancy</div><div class="v">${fmtNum(h.occupancyPercent, 0)}%</div></div>
        <div class="detail-item"><div class="k">Specialties</div><div class="v">${esc((h.specialties || []).join(', ') || '-')}</div></div>
      </div>
      <div class="section-title">Incoming and past ambulance transfers</div>
      ${dispatches.length ? `<div class="table-wrap"><table class="data-table"><thead><tr><th>Dispatch</th><th>Emergency</th><th>Vehicle</th><th>Status</th><th>Patients</th><th>Assigned</th></tr></thead><tbody>
        ${dispatches.map((d) => `<tr><td><span class="code-pill">${esc(d.code)}</span></td><td>${esc(d.emergency ? d.emergency.code : '-')}</td><td>${esc(d.vehicle ? d.vehicle.code : '-')}</td><td>${statusBadge(d.status)}</td><td>${d.status === 'Completed' ? d.patientsAdmitted : '-'}</td><td class="small nowrap">${fmtDateTime(d.assignedAt)}</td></tr>`).join('')}</tbody></table></div>`
        : '<p class="muted small">No transfers recorded for this hospital.</p>'}`;
    m.footer.innerHTML = `<button class="btn btn-outline" data-close>Close</button><button class="btn btn-outline" data-cap>${icon('bed', 'icon-sm')}Update capacity</button><button class="btn btn-primary" data-edit>${icon('pencil', 'icon-sm')}Edit</button>`;
    m.footer.querySelector('[data-edit]').onclick = () => { m.close(); openHospitalForm(h, onChanged); };
    m.footer.querySelector('[data-cap]').onclick = () => { m.close(); openCapacity(h, onChanged); };
  } catch (err) { m.body.innerHTML = errorHtml(err); }
}

export default { id: 'hospitals', title: 'Hospitals', subtitle: 'Fictional hospital network and bed capacity', icon: 'hospital', render };
