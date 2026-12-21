// Dashboard - live operational overview. Every number comes from the backend.
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtNum, timeAgo, severityBadge, statusBadge, typeIcon, sampleBadge, errorHtml, emptyHtml,
  TYPE_COLORS, loadingHtml,
} from './components.js';
import { openEmergencyDetail, openEmergencyForm } from './emergencies.js';

let charts = [];
function destroyCharts() { charts.forEach((c) => c.destroy()); charts = []; }

function kpi(cls, iconName, label, value, sub = '') {
  return `<div class="card kpi ${cls}"><div class="kpi-icon">${icon(iconName, 'icon-lg')}</div>
    <div class="kpi-body"><div class="kpi-label">${esc(label)}</div><div class="kpi-value">${fmtNum(value)}</div>
    ${sub ? `<div class="kpi-sub">${sub}</div>` : ''}</div></div>`;
}

async function render(el) {
  el.innerHTML = `<div class="page-head"><div><h2>Operations overview</h2>
      <p>Live picture of the simulated Islamabad control room: open incidents, unit availability and recent activity.</p></div>
      <div class="actions">
        <button class="btn btn-outline" data-refresh>${icon('refresh-cw', 'icon-sm')}Refresh</button>
        <a class="btn btn-outline" href="#/dispatch">${icon('navigation', 'icon-sm')}Dispatch Center</a>
        <button class="btn btn-danger" data-new>${icon('plus', 'icon-sm')}Register Emergency</button></div></div>
    <div id="dash">${loadingHtml('Loading live statistics...')}</div>`;
  el.querySelector('[data-new]').onclick = () => openEmergencyForm(null, () => load(el));
  el.querySelector('[data-refresh]').onclick = () => load(el);
  await load(el);
  const timer = setInterval(() => { if (!document.hidden && !document.querySelector('.modal-backdrop')) load(el, true); }, 30000);
  return () => { clearInterval(timer); destroyCharts(); };
}

async function load(el, quiet = false) {
  const box = el.querySelector('#dash');
  if (!box) return;
  try {
    const [s, recent, analytics] = await Promise.all([
      api.get('/api/dashboard/stats'), api.get('/api/dashboard/recent'), api.get('/api/dashboard/analytics')]);
    destroyCharts();
    box.innerHTML = `
      <div class="grid grid-4">
        ${kpi('', 'siren', 'Total emergencies', s.totalEmergencies, s.sampleRecords ? `${fmtNum(s.sampleRecords)} sample records` : 'registered in total')}
        ${kpi('amber', 'clock', 'Pending emergencies', s.pendingEmergencies, 'awaiting dispatch')}
        ${kpi('red', 'triangle-alert', 'Critical (open)', s.criticalEmergencies, 'severity: critical')}
        ${kpi('violet', 'navigation', 'Active dispatches', s.activeDispatches, 'assigned or on the way')}
        ${kpi('green', 'circle-check', 'Available vehicles', s.availableVehicles, `of ${fmtNum(s.totalVehicles)} units`)}
        ${kpi('orange', 'truck', 'Busy vehicles', s.busyVehicles, `${fmtNum(s.maintenanceVehicles)} in maintenance`)}
        ${kpi('sky', 'check', 'Completed emergencies', s.completedEmergencies, `${fmtNum(s.cancelledEmergencies)} cancelled`)}
        ${kpi('slate', 'hospital', 'Total hospitals', s.totalHospitals, `${fmtNum(s.availableBeds)} beds free (simulated)`)}
      </div>

      <div class="grid dash-grid mt-3">
        <div class="card span-2"><div class="card-header"><div><div class="card-title">${icon('activity')}Emergency trend</div>
          <div class="card-sub">Registrations per day over the last 7 days, by type</div></div></div>
          <div class="card-body"><div class="chart-box"><canvas id="trendChart"></canvas></div></div></div>
        <div class="card"><div class="card-header"><div><div class="card-title">${icon('chart-pie')}Emergency types</div>
          <div class="card-sub">All registered emergencies</div></div></div>
          <div class="card-body"><div class="chart-box"><canvas id="typeChart"></canvas></div></div></div>
      </div>

      <div class="grid dash-grid mt-3">
        <div class="card span-2"><div class="card-header"><div class="card-title">${icon('siren')}Recent emergencies</div>
          <a class="btn btn-sm btn-ghost" href="#/emergencies">View all ${icon('arrow-right', 'icon-sm')}</a></div>
          <div class="card-body flush" id="recentList"></div></div>
        <div class="card"><div class="card-header"><div class="card-title"><span class="pulse-dot"></span>Critical alerts</div>
          <span class="tiny muted">pending · priority order</span></div>
          <div class="card-body flush" id="alertList"></div></div>
      </div>

      <div class="grid dash-grid mt-3">
        <div class="card span-2"><div class="card-header"><div class="card-title">${icon('navigation')}Active dispatches</div>
          <a class="btn btn-sm btn-ghost" href="#/dispatch">Manage ${icon('arrow-right', 'icon-sm')}</a></div>
          <div class="card-body flush" id="activeList"></div></div>
        <div class="card"><div class="card-header"><div class="card-title">${icon('truck')}Vehicle availability</div></div>
          <div class="card-body" id="availability"></div></div>
      </div>

      <div class="grid grid-2 mt-3">
        <div class="card"><div class="card-header"><div class="card-title">${icon('history')}Recent activity</div>
          <span class="tiny muted">audit log (stack, newest on top)</span></div>
          <div class="card-body flush" id="activity"></div></div>
        <div class="card"><div class="card-header"><div class="card-title">${icon('zap')}Quick actions</div></div>
          <div class="card-body quick-actions">
            <button class="quick" data-qa="new">${icon('plus')}<b>Register emergency</b><span>Log a new incident call</span></button>
            <a class="quick" href="#/dispatch">${icon('list-ordered')}<b>Triage queue</b><span>${fmtNum(s.pendingEmergencies)} waiting for a unit</span></a>
            <a class="quick" href="#/map">${icon('map')}<b>City map</b><span>Routes and road network</span></a>
            <a class="quick" href="#/vehicles">${icon('truck')}<b>Fleet status</b><span>${fmtNum(s.availableVehicles)} units available</span></a>
            <a class="quick" href="#/hospitals">${icon('hospital')}<b>Hospital capacity</b><span>${fmtNum(s.operationalHospitals)} operational</span></a>
            <a class="quick" href="#/reports">${icon('chart-column')}<b>Reports</b><span>Analytics from stored records</span></a>
          </div></div>
      </div>`;

    box.querySelector('[data-qa="new"]').onclick = () => openEmergencyForm(null, () => load(el));
    renderRecent(box.querySelector('#recentList'), recent.recentEmergencies);
    renderAlerts(box.querySelector('#alertList'), recent.criticalAlerts);
    renderActive(box.querySelector('#activeList'), recent.activeDispatches);
    renderAvailability(box.querySelector('#availability'), analytics.vehicleAvailability);
    renderActivity(box.querySelector('#activity'), recent.recentActivity);
    renderCharts(analytics);
  } catch (err) {
    if (!quiet) box.innerHTML = `<div class="card">${errorHtml(err)}</div>`;
  }
}

function renderRecent(c, items) {
  if (!items.length) { c.innerHTML = emptyHtml('No emergencies yet', 'Registered emergencies will appear here.', 'siren'); return; }
  c.innerHTML = `<div class="list">${items.map((e) => `<div class="list-row clickable" data-id="${e.id}">
    ${typeIcon(e.type)}<div class="grow"><div class="row" style="gap:8px"><span class="cell-main">${esc(e.code)}</span>${severityBadge(e.severity)}${sampleBadge(e.sample)}</div>
    <div class="cell-sub ellipsis">${esc(e.description)}</div></div>
    <div class="right nowrap"><div>${statusBadge(e.status)}</div><div class="cell-sub">${esc(e.locationName)} · ${timeAgo(e.createdAt)}</div></div></div>`).join('')}</div>`;
  c.querySelectorAll('[data-id]').forEach((r) => { r.onclick = () => openEmergencyDetail(Number(r.dataset.id)); });
}

function renderAlerts(c, items) {
  if (!items.length) { c.innerHTML = emptyHtml('All clear', 'No critical or high-severity emergencies are waiting.', 'shield-check'); return; }
  c.innerHTML = `<div class="list">${items.map((e, i) => `<div class="list-row clickable alert-row" data-id="${e.id}">
    <span class="rank">${i + 1}</span><div class="grow"><div class="row" style="gap:8px"><span class="cell-main">${esc(e.code)}</span>${severityBadge(e.severity)}</div>
    <div class="cell-sub ellipsis">${esc(e.type)} · ${esc(e.locationName)} · waiting ${timeAgo(e.createdAt).replace(' ago', '')}</div></div>
    <a class="btn btn-xs btn-danger" href="#/dispatch?emergency=${e.id}">Dispatch</a></div>`).join('')}</div>`;
  c.querySelectorAll('[data-id]').forEach((r) => {
    r.onclick = (ev) => { if (!ev.target.closest('a')) openEmergencyDetail(Number(r.dataset.id)); };
  });
}

function renderActive(c, items) {
  if (!items.length) { c.innerHTML = emptyHtml('No active dispatches', 'Assigned units will be listed here.', 'navigation'); return; }
  c.innerHTML = `<div class="table-wrap"><table class="data-table"><thead><tr><th>Dispatch</th><th>Emergency</th><th>Unit</th><th>Route</th><th>Status</th></tr></thead><tbody>
    ${items.map((d) => `<tr><td><span class="code-pill">${esc(d.code)}</span></td>
      <td><div class="cell-main">${esc(d.emergency ? d.emergency.code : '-')}</div><div class="cell-sub">${esc(d.emergency ? d.emergency.locationName : '')}</div></td>
      <td><div class="cell-flex">${typeIcon(d.vehicle ? d.vehicle.type : '', true)}<span>${esc(d.vehicle ? d.vehicle.code : '-')}</span></div></td>
      <td class="nowrap">${fmtNum(d.sceneRoute.distanceKm, 1)} km · ~${fmtNum(d.sceneRoute.etaMinutes, 0)} min</td>
      <td>${statusBadge(d.status)}</td></tr>`).join('')}</tbody></table></div>`;
}

function renderAvailability(c, data) {
  c.innerHTML = Object.entries(data).map(([type, st]) => {
    const total = st.Available + st.Dispatched + st.Maintenance || 1;
    return `<div class="avail-row"><div class="row-between"><div class="cell-flex">${typeIcon(type, true)}<b>${esc(type)}</b></div>
      <span class="small muted">${st.Available}/${total} available</span></div>
      <div class="stacked-bar"><span class="a" style="width:${(st.Available / total) * 100}%"></span><span class="d" style="width:${(st.Dispatched / total) * 100}%"></span><span class="m" style="width:${(st.Maintenance / total) * 100}%"></span></div></div>`;
  }).join('') + `<div class="row wrap legend-inline"><span><i class="lg a"></i>Available</span><span><i class="lg d"></i>Dispatched</span><span><i class="lg m"></i>Maintenance</span></div>`;
}

function renderActivity(c, items) {
  if (!items.length) { c.innerHTML = emptyHtml('No activity recorded', '', 'history'); return; }
  c.innerHTML = `<div class="list">${items.map((a) => `<div class="list-row"><span class="activity-dot"></span>
    <div class="grow"><div class="small" style="color:var(--text-2)">${esc(a.summary)}</div>
    <div class="cell-sub">${esc(a.actor)} · ${timeAgo(a.timestamp)}</div></div></div>`).join('')}</div>`;
}

function renderCharts(a) {
  if (!window.Chart) return;
  const labels = a.trend.labels.map((d) => new Date(d + 'T00:00:00').toLocaleDateString(undefined, { weekday: 'short', day: 'numeric' }));
  charts.push(new window.Chart(document.getElementById('trendChart'), {
    type: 'bar',
    data: { labels, datasets: Object.entries(a.trend.series).map(([t, data]) => ({ label: t, data, backgroundColor: TYPE_COLORS[t], borderRadius: 5, maxBarThickness: 26 })) },
    options: { scales: { x: { stacked: true, grid: { display: false } }, y: { stacked: true, beginAtZero: true, ticks: { precision: 0 } } }, plugins: { legend: { position: 'top', align: 'end' } } },
  }));
  const byType = a.types.byType;
  charts.push(new window.Chart(document.getElementById('typeChart'), {
    type: 'doughnut',
    data: { labels: Object.keys(byType), datasets: [{ data: Object.values(byType), backgroundColor: Object.keys(byType).map((t) => TYPE_COLORS[t]), borderColor: '#151f30', borderWidth: 3, hoverOffset: 6 }] },
    options: { cutout: '68%', plugins: { legend: { position: 'bottom' } } },
  }));
}

export default { id: 'dashboard', title: 'Dashboard', subtitle: 'Emergency operations overview', icon: 'layout-dashboard', render };
