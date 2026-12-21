// Dispatch Center - triage queues, vehicle recommendation (Dijkstra), assignment and dispatch lifecycle.
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtDateTime, timeAgo, fmtNum, severityBadge, statusBadge, typeIcon, loadingHtml, errorHtml, emptyHtml,
  openModal, confirmDialog, withBusy, toast, toastError, showErrors, clearErrors,
} from './components.js';
import { dataChanged, locationName, getNetwork } from './store.js';
import { openEmergencyDetail } from './emergencies.js';

async function render(el, params) {
  await getNetwork();
  const state = { tab: 'priority', selected: params.emergency ? Number(params.emergency) : null, activeFilter: 'active' };
  el.innerHTML = `<div class="page-head"><div><h2>Dispatch center</h2>
      <p>Pending emergencies are triaged with a binary-heap priority queue (severity, then waiting time). Recommendations use Dijkstra's shortest path over open roads. Nothing is dispatched until you confirm.</p></div>
      <div class="actions"><button class="btn btn-outline" data-refresh>${icon('refresh-cw', 'icon-sm')}Refresh</button></div></div>
    <div class="dispatch-grid">
      <div class="card queue-card">
        <div class="card-head"><div><h3>${icon('list-ordered', 'icon-sm')} Pending queue</h3><p id="qcount" class="small muted"></p></div>
          <div class="segmented" data-tabs><button data-v="priority" class="active">Priority</button><button data-v="fifo">Arrival (FIFO)</button></div></div>
        <div id="queue">${loadingHtml()}</div>
        <div id="heap" class="heap-strip"></div>
      </div>
      <div class="card rec-card"><div id="rec">${emptyHtml('Select an emergency', 'Choose a pending emergency from the queue to see the recommended unit, route and hospital.', 'navigation')}</div></div>
    </div>
    <div class="card mt-3">
      <div class="card-head"><div><h3>${icon('radio', 'icon-sm')} Dispatch records</h3><p class="small muted">Assigned → On The Way → Completed, or Cancelled. Stored in a linked list (newest first).</p></div>
        <div class="segmented" data-filter>${[['active', 'Active'], ['Completed', 'Completed'], ['Cancelled', 'Cancelled'], ['all', 'All']].map(([v, l]) => `<button data-v="${v}" class="${v === 'active' ? 'active' : ''}">${l}</button>`).join('')}</div></div>
      <div id="dispatches">${loadingHtml()}</div>
    </div>`;

  const queueEl = el.querySelector('#queue');
  let queueData = null;

  const drawQueue = () => {
    if (!queueData) return;
    const list = state.tab === 'priority' ? queueData.priority : queueData.fifo;
    el.querySelector('#qcount').textContent = `${queueData.pendingCount} pending · ${state.tab === 'priority' ? 'served by extract-max' : 'served first-come, first-served'}`;
    if (!list.length) { queueEl.innerHTML = emptyHtml('Queue is empty', 'No pending emergencies. New registrations appear here immediately.', 'circle-check'); return; }
    queueEl.innerHTML = `<div class="queue-list">${list.map((e) => `
      <button class="queue-item ${e.id === state.selected ? 'selected' : ''} sev-${e.severity.toLowerCase()}" data-id="${e.id}">
        <span class="rank">${state.tab === 'priority' ? e.rank : e.position}</span>
        ${typeIcon(e.type, true)}
        <span class="qi-main"><span class="qi-title"><b>${esc(e.code)}</b> ${severityBadge(e.severity)}</span>
          <span class="qi-sub">${esc(e.locationName)} · ${esc(e.type)} · ${fmtNum(e.peopleAffected)} affected</span></span>
        <span class="qi-time">${timeAgo(e.createdAt)}</span>
      </button>`).join('')}</div>`;
    el.querySelector('#heap').innerHTML = state.tab === 'priority' && queueData.heapArray.length
      ? `<div class="tiny faint mb-1">${icon('binary', 'icon-sm')} Underlying heap array (index 0 = root):</div><div class="heap-cells">${queueData.heapArray.map((c, i) => `<span title="index ${i}"><i>${i}</i>${esc(c)}</span>`).join('')}</div>` : '';
  };

  const loadQueue = async () => {
    try {
      queueData = await api.get('/api/dispatches/queue');
      if (state.selected == null && queueData.priority.length) state.selected = queueData.priority[0].id;
      drawQueue();
    } catch (err) { queueEl.innerHTML = errorHtml(err); }
  };

  const recEl = el.querySelector('#rec');
  const loadRec = async () => {
    if (state.selected == null) return;
    recEl.innerHTML = loadingHtml('Computing shortest paths...');
    try {
      const r = await api.get(`/api/dispatches/recommend/${state.selected}`);
      drawRec(r);
    } catch (err) { recEl.innerHTML = errorHtml(err); }
  };

  const drawRec = (r) => {
    const e = r.emergency;
    const head = `<div class="rec-head">${typeIcon(e.type)}<div><h3>${esc(e.code)} · ${esc(e.type)}</h3>
        <p class="small muted">${esc(e.locationName)} · ${fmtNum(e.peopleAffected)} affected · ${esc(e.callerName)} · registered ${timeAgo(e.createdAt)}</p></div>
        <div class="rec-badges">${severityBadge(e.severity)}${statusBadge(e.status)}</div></div>
      <p class="rec-desc">${esc(e.description)}</p>
      <div class="row wrap" style="gap:8px"><button class="btn btn-sm btn-ghost" data-detail>${icon('eye', 'icon-sm')}Emergency details</button></div>`;
    if (!r.eligible) {
      recEl.innerHTML = `${head}<div class="form-alert warn mt-2">${icon('triangle-alert', 'icon-sm')}<div><b>No unit can be recommended.</b> ${esc(r.reason || '')}</div></div>`;
      recEl.querySelector('[data-detail]').onclick = () => openEmergencyDetail(e.id, refreshAll);
      return;
    }
    const rec = r.recommendedVehicle;
    let chosenVehicle = rec.id;
    let chosenHospital = r.recommendedHospital ? r.recommendedHospital.id : 0;
    const medical = e.type === 'Medical';
    recEl.innerHTML = `${head}
      <div class="section-title">Recommended ${esc(r.requiredVehicleType)}</div>
      <div class="rec-best">
        <div class="rb-main">${typeIcon(rec.type)}<div><b>${esc(rec.code)}</b> · ${esc(rec.name)}<div class="small muted">At ${esc(rec.locationName)} · ${esc(rec.station)}</div></div></div>
        <div class="rb-stats"><div><span>${fmtNum(rec.route.distanceKm, 1)}</span> km</div><div><span>~${fmtNum(rec.route.etaMinutes, 0)}</span> min*</div></div>
        <div class="route-line">${routeHtml(rec.route.path)}</div>
        ${r.tieBrokenByRotation ? `<div class="tiny faint">${icon('refresh-cw', 'icon-sm')} Several units are equally close; the tie was broken by the circular-queue round-robin rotation.</div>` : ''}
      </div>
      <div class="section-title">All available candidates <span class="faint tiny">(sorted by road distance, insertion sort)</span></div>
      <div class="cand-list">${r.candidates.map((c) => `<label class="cand ${c.id === chosenVehicle ? 'on' : ''}">
          <input type="radio" name="veh" value="${c.id}" ${c.id === chosenVehicle ? 'checked' : ''}>
          <span><b>${esc(c.code)}</b> <span class="muted small">${esc(c.locationName)}</span></span>
          <span class="small">${fmtNum(c.route.distanceKm, 1)} km · ~${fmtNum(c.route.etaMinutes, 0)} min</span>
          ${c.id === rec.id ? '<span class="badge badge-green">Best</span>' : '<span></span>'}</label>`).join('')}</div>
      ${medical ? `<div class="section-title">Destination hospital</div>
        ${r.hospitalCandidates.length ? `<div class="cand-list">${r.hospitalCandidates.map((h) => `<label class="cand ${h.id === chosenHospital ? 'on' : ''}">
          <input type="radio" name="hosp" value="${h.id}" ${h.id === chosenHospital ? 'checked' : ''}>
          <span><b>${esc(h.name)}</b> <span class="muted small">${esc(h.locationName)}</span></span>
          <span class="small">${fmtNum(h.route.distanceKm, 1)} km from scene · ${h.availableCapacity}/${h.totalCapacity} beds</span>
          ${h.id === r.recommendedHospital.id ? '<span class="badge badge-green">Nearest</span>' : '<span></span>'}</label>`).join('')}
          <label class="cand ${chosenHospital === 0 ? 'on' : ''}"><input type="radio" name="hosp" value="0" ${chosenHospital === 0 ? 'checked' : ''}><span class="muted">No hospital transfer</span><span></span><span></span></label></div>` : ''}` : ''}
      ${r.warnings.map((w) => `<div class="form-alert warn mt-2">${icon('triangle-alert', 'icon-sm')}<div>${esc(w)}</div></div>`).join('')}
      <div class="rec-actions">
        <p class="tiny faint">* Estimated arrival time from simulated road distance and the configured simulation speed for this vehicle type. Not real traffic data.</p>
        <button class="btn btn-danger btn-lg" data-assign data-busy="Dispatching...">${icon('navigation', 'icon-sm')}Confirm dispatch</button>
      </div>`;
    recEl.querySelector('[data-detail]').onclick = () => openEmergencyDetail(e.id, refreshAll);
    recEl.querySelectorAll('input[name=veh]').forEach((i) => i.addEventListener('change', () => {
      chosenVehicle = Number(i.value);
      recEl.querySelectorAll('input[name=veh]').forEach((x) => x.closest('.cand').classList.toggle('on', x.checked));
    }));
    recEl.querySelectorAll('input[name=hosp]').forEach((i) => i.addEventListener('change', () => {
      chosenHospital = Number(i.value);
      recEl.querySelectorAll('input[name=hosp]').forEach((x) => x.closest('.cand').classList.toggle('on', x.checked));
    }));
    recEl.querySelector('[data-assign]').onclick = async (ev) => {
      const btn = ev.currentTarget; // capture now: currentTarget is null after the await below
      const v = r.candidates.find((c) => c.id === chosenVehicle);
      const hosp = medical ? r.hospitalCandidates.find((h) => h.id === chosenHospital) : null;
      const ok = await confirmDialog({
        title: `Dispatch ${v.code} to ${e.code}?`,
        message: `<b>${esc(v.code)}</b> (${esc(v.name)}) will be marked Dispatched and sent ${fmtNum(v.route.distanceKm, 1)} km to ${esc(e.locationName)}${hosp ? `, then to <b>${esc(hosp.name)}</b>` : ''}.`,
        confirmLabel: 'Dispatch now', danger: false,
      });
      if (!ok) return;
      await withBusy(btn, async () => {
        try {
          const res = await api.post('/api/dispatches/assign', { emergencyId: e.id, vehicleId: v.id, hospitalId: medical ? (chosenHospital || null) : null });
          toast('success', 'Unit dispatched', `${res.dispatch.code}: ${v.code} → ${e.code}`);
          state.selected = null;
          dataChanged();
          refreshAll();
        } catch (err) { toastError(err, 'Dispatch failed'); refreshAll(); }
      });
    };
  };

  const dispEl = el.querySelector('#dispatches');
  const loadDispatches = async () => {
    try {
      const res = await api.get('/api/dispatches', { status: state.activeFilter });
      if (!res.items.length) {
        dispEl.innerHTML = emptyHtml(state.activeFilter === 'active' ? 'No active dispatches' : 'No dispatch records', 'Dispatched units appear here until the job is completed or cancelled.', 'radio');
        return;
      }
      dispEl.innerHTML = `<div class="dispatch-cards">${res.items.map(dispatchCard).join('')}</div>`;
    } catch (err) { dispEl.innerHTML = errorHtml(err); }
  };

  dispEl.addEventListener('click', async (ev) => {
    const b = ev.target.closest('[data-dact]');
    if (!b) return;
    const id = Number(b.dataset.id);
    const act = b.dataset.dact;
    if (act === 'em') return openEmergencyDetail(Number(b.dataset.em), refreshAll);
    if (act === 'otw') {
      await withBusy(b, async () => {
        try { await api.put(`/api/dispatches/${id}/status`, { status: 'On The Way' }); toast('success', 'Status updated', 'The unit is now on the way.'); dataChanged(); refreshAll(); } catch (err) { toastError(err); }
      });
    }
    if (act === 'complete') completeDispatch(id, b.dataset.hosp === '1', Number(b.dataset.people), refreshAll);
    if (act === 'cancel') cancelDispatch(id, b.dataset.code, refreshAll);
  });

  el.querySelectorAll('[data-tabs] button').forEach((b) => b.onclick = () => {
    state.tab = b.dataset.v;
    el.querySelectorAll('[data-tabs] button').forEach((x) => x.classList.toggle('active', x === b));
    drawQueue();
  });
  el.querySelectorAll('[data-filter] button').forEach((b) => b.onclick = () => {
    state.activeFilter = b.dataset.v;
    el.querySelectorAll('[data-filter] button').forEach((x) => x.classList.toggle('active', x === b));
    loadDispatches();
  });
  queueEl.addEventListener('click', (ev) => {
    const q = ev.target.closest('.queue-item');
    if (!q) return;
    state.selected = Number(q.dataset.id);
    drawQueue();
    loadRec();
  });

  async function refreshAll() {
    await loadQueue();
    if (state.selected != null) {
      const stillPending = queueData && queueData.priority.some((e) => e.id === state.selected);
      if (!stillPending && !params.emergency && queueData && queueData.priority.length) state.selected = queueData.priority[0].id;
      await loadRec();
    } else {
      recEl.innerHTML = emptyHtml('Select an emergency', 'Choose a pending emergency from the queue to see the recommended unit, route and hospital.', 'navigation');
    }
    await loadDispatches();
  }
  el.querySelector('[data-refresh]').onclick = refreshAll;
  await refreshAll();
  const timer = setInterval(() => { if (!document.querySelector('.modal-backdrop')) { loadQueue(); loadDispatches(); } }, 30000);
  return () => clearInterval(timer);
}

function routeHtml(path) {
  return path.map((id, i) => `<span class="route-node ${i === 0 ? 'start' : i === path.length - 1 ? 'end' : ''}" title="${esc(locationName(id))}">${esc(id)}</span>`)
    .join(`<span class="route-arrow">${icon('chevron-right', 'icon-xs')}</span>`);
}

function dispatchCard(d) {
  const e = d.emergency || {};
  const v = d.vehicle || {};
  const active = d.status === 'Assigned' || d.status === 'On The Way';
  return `<div class="dispatch-card status-${d.status.replace(/\s/g, '').toLowerCase()}">
    <div class="dc-head"><span class="code-pill">${esc(d.code)}</span>${statusBadge(d.status)}<span class="faint tiny" style="margin-left:auto">${fmtDateTime(d.assignedAt)}</span></div>
    <div class="dc-body">
      <div class="dc-row">${typeIcon(v.type || e.type, true)}<div><b>${esc(v.code || 'Unit removed')}</b> <span class="muted small">${esc(v.name || '')}</span></div></div>
      <div class="dc-row">${icon('siren', 'icon-sm')}<div><button class="link" data-dact="em" data-em="${e.id}">${esc(e.code || '-')}</button> ${e.severity ? severityBadge(e.severity) : ''} <span class="muted small">${esc(e.locationName || '')}</span></div></div>
      <div class="dc-row">${icon('route', 'icon-sm')}<div class="small">${esc(d.startLocationName)} → ${esc(e.locationName || '')} · ${fmtNum(d.sceneRoute.distanceKm, 1)} km · ~${fmtNum(d.sceneRoute.etaMinutes, 0)} min (est.)</div></div>
      ${d.hospital ? `<div class="dc-row">${icon('hospital', 'icon-sm')}<div class="small">${esc(d.hospital.name)} · ${fmtNum(d.hospitalRoute.distanceKm, 1)} km from scene${d.status === 'Completed' ? ` · ${d.patientsAdmitted} admitted` : ''}</div></div>` : ''}
      ${d.cancelReason ? `<div class="dc-row">${icon('info', 'icon-sm')}<div class="small muted">${esc(d.cancelReason)}</div></div>` : ''}
      <div class="dc-row faint tiny">${icon('user', 'icon-xs')} by ${esc(d.assignedBy || 'system')}${d.completedAt ? ` · closed ${fmtDateTime(d.completedAt)}` : ''}</div>
    </div>
    ${active ? `<div class="dc-actions">
      ${d.status === 'Assigned' ? `<button class="btn btn-sm btn-outline" data-dact="otw" data-id="${d.id}" data-busy="Updating...">${icon('navigation', 'icon-sm')}On the way</button>` : ''}
      <button class="btn btn-sm btn-success" data-dact="complete" data-id="${d.id}" data-hosp="${d.hospital ? 1 : 0}" data-people="${e.peopleAffected || 1}">${icon('circle-check', 'icon-sm')}Complete</button>
      <button class="btn btn-sm btn-ghost danger-text" data-dact="cancel" data-id="${d.id}" data-code="${esc(d.code)}">${icon('ban', 'icon-sm')}Cancel</button>
    </div>` : ''}
  </div>`;
}

function completeDispatch(id, hasHospital, people, after) {
  const body = document.createElement('form');
  body.noValidate = true;
  body.innerHTML = `<p class="muted">The emergency is closed and moved to history, and the vehicle becomes available again at its final location.</p>
    ${hasHospital ? `<div class="field mt-2" data-field="patientsAdmitted"><label>Patients admitted to hospital</label>
      <input class="input" type="number" name="patientsAdmitted" min="0" max="10000" value="${Math.max(1, Math.min(people, 50))}">
      <div class="hint">Reduces the hospital's available capacity (limited to its free beds).</div></div>` : ''}`;
  const m = openModal({
    title: 'Complete dispatch', body, size: 'sm',
    footer: `<button class="btn btn-outline" data-close>Back</button><button class="btn btn-success" data-ok data-busy="Completing...">${icon('circle-check', 'icon-sm')}Mark completed</button>`,
  });
  m.el.querySelector('[data-ok]').onclick = async (ev) => {
    clearErrors(body);
    const payload = {};
    if (hasHospital) payload.patientsAdmitted = Number(body.querySelector('[name=patientsAdmitted]').value);
    await withBusy(ev.currentTarget, async () => {
      try {
        const res = await api.post(`/api/dispatches/${id}/complete`, payload);
        m.close();
        toast('success', 'Dispatch completed', `${res.dispatch.code} closed.${res.dispatch.hospital ? ` ${res.dispatch.patientsAdmitted} patient(s) admitted.` : ''}`);
        dataChanged(); after();
      } catch (err) { showErrors(body, err); }
    });
  };
  body.addEventListener('submit', (ev) => ev.preventDefault());
}

async function cancelDispatch(id, code, after) {
  const r = await confirmDialog({
    title: `Cancel ${code}?`,
    message: 'The vehicle is released and becomes available again.',
    confirmLabel: 'Cancel dispatch',
    extraHtml: `<div class="field mt-2"><label>Reason</label><input class="input" name="reason" maxlength="300" placeholder="e.g. Unit broke down, false alarm"></div>
      <label class="check mt-2"><input type="checkbox" name="requeue" checked> Return the emergency to the pending queue (otherwise it is cancelled)</label>`,
  });
  if (!r) return;
  try {
    await api.post(`/api/dispatches/${id}/cancel`, { reason: r.reason || '', requeue: !!r.requeue });
    toast('success', 'Dispatch cancelled', r.requeue ? 'The emergency is back in the pending queue.' : 'The emergency was cancelled and moved to history.');
    dataChanged(); after();
  } catch (err) { toastError(err); }
}

export default { id: 'dispatch', title: 'Dispatch Center', navLabel: 'Dispatch Center', subtitle: 'Triage queues and unit assignment', icon: 'navigation', badge: true, render };
