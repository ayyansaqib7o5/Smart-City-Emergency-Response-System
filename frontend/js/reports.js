// Reports & Analytics - aggregated statistics computed by the backend ReportManager.
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtNum, statusBadge, typeIcon, sampleBadge, loadingHtml, errorHtml, TYPE_COLORS, SEVERITY_COLORS, STATUS_COLORS, chartDefaults,
} from './components.js';

let charts = [];
function destroyCharts() { charts.forEach((c) => c.destroy()); charts = []; }

async function render(el) {
  const state = { source: 'all', days: 14 };
  el.innerHTML = `<div class="page-head"><div><h2>Reports &amp; analytics</h2>
      <p>Statistics calculated from stored records. Response times are simulated estimates derived from road distance and configured vehicle speeds, not real-world measurements.</p></div>
      <div class="actions">
        <div class="segmented" data-source><button data-v="all" class="active">All records</button><button data-v="operational">Operational</button><button data-v="sample">Sample</button></div>
        <select class="select" name="days"><option value="7">Last 7 days</option><option value="14" selected>Last 14 days</option><option value="30">Last 30 days</option><option value="90">Last 90 days</option></select>
        <button class="btn btn-outline" data-print>${icon('file-text', 'icon-sm')}Print</button>
      </div></div>
    <div id="body">${loadingHtml()}</div>`;
  const body = el.querySelector('#body');

  const load = async () => {
    body.innerHTML = loadingHtml();
    try {
      const params = { source: state.source };
      const [ov, tr, vu, hs] = await Promise.all([
        api.get('/api/reports/overview', params), api.get('/api/reports/trends', { ...params, days: state.days }),
        api.get('/api/reports/vehicle-utilization', params), api.get('/api/reports/hospitals'),
      ]);
      draw(ov, tr, vu, hs);
    } catch (err) { body.innerHTML = errorHtml(err); }
  };

  const draw = (ov, tr, vu, hs) => {
    destroyCharts();
    // The record-source filter only matters when demonstration records exist.
    if (state.source === 'all') el.querySelector('[data-source]').hidden = ov.recordCounts.sample === 0;
    const b = ov.breakdown;
    const completionRate = ov.totalEmergencies ? Math.round((ov.completedEmergencies / ov.totalEmergencies) * 100) : 0;
    body.innerHTML = `
      ${state.source === 'operational' && ov.totalEmergencies === 0 ? `<div class="form-alert info mb-3">${icon('info', 'icon-sm')}<div>No operational (non-sample) records yet. Register emergencies to see real operational statistics here.</div></div>` : ''}
      <div class="grid grid-4 mb-3">
        ${kpi('Emergencies', fmtNum(ov.totalEmergencies), 'siren', '', ov.recordCounts.sample ? `${ov.recordCounts.sample} sample · ${ov.recordCounts.operational} operational` : 'all stored records')}
        ${kpi('Completion rate', `${completionRate}%`, 'circle-check', 'green', `${ov.completedEmergencies} completed`)}
        ${kpi('Avg. simulated response', ov.totalDispatches ? `${fmtNum(ov.averageSimulatedResponseMinutes, 1)} min` : '-', 'timer', 'amber', `avg. route ${fmtNum(ov.averageRouteDistanceKm, 1)} km`)}
        ${kpi('Avg. handling time', ov.averageHandlingMinutes ? `${fmtNum(ov.averageHandlingMinutes, 0)} min` : '-', 'clock', 'violet', `time to assign ${fmtNum(ov.averageTimeToAssignMinutes, 1)} min`)}
      </div>
      <div class="grid grid-3 mb-3">
        <div class="card span-2"><div class="card-head"><h3>${icon('chart-column', 'icon-sm')} Emergency trend</h3><span class="small muted">registrations per day by type</span></div><div class="chart-box tall"><canvas id="rTrend"></canvas></div></div>
        <div class="card"><div class="card-head"><h3>${icon('chart-pie', 'icon-sm')} By type</h3></div><div class="chart-box tall"><canvas id="rType"></canvas></div></div>
      </div>
      <div class="grid grid-3 mb-3">
        <div class="card"><div class="card-head"><h3>${icon('triangle-alert', 'icon-sm')} By severity</h3></div><div class="chart-box"><canvas id="rSev"></canvas></div></div>
        <div class="card"><div class="card-head"><h3>${icon('activity', 'icon-sm')} By status</h3></div><div class="chart-box"><canvas id="rStatus"></canvas></div></div>
        <div class="card"><div class="card-head"><h3>${icon('calendar', 'icon-sm')} Monthly volume</h3></div><div class="chart-box"><canvas id="rMonth"></canvas></div></div>
      </div>
      <div class="grid mb-3">
        <div class="card"><div class="card-head"><h3>${icon('truck', 'icon-sm')} Vehicle utilisation</h3><span class="small muted">current fleet utilisation ${fmtNum(vu.currentUtilizationPercent, 1)}%</span></div>
          <div class="util-types">${Object.entries(vu.byType).map(([t, v]) => `<div class="util-type">${typeIcon(t, true)}<div><b>${esc(t)}</b><div class="tiny faint">${v.dispatches} dispatches · ${v.vehicles} vehicles · ${fmtNum(v.avgPerVehicle, 1)} per vehicle</div></div></div>`).join('')}</div>
          <div class="table-wrap"><table class="data-table compact"><thead><tr><th>Vehicle</th><th>Status</th><th class="right">Dispatches</th><th class="right">Completed</th><th class="right">Cancelled</th><th class="right">Distance</th></tr></thead><tbody>
          ${[...vu.units].sort((a, c) => c.dispatches - a.dispatches).map((u) => `<tr><td><div class="cell-flex">${typeIcon(u.type, true)}<span>${esc(u.code)}</span></div></td><td>${statusBadge(u.status)}</td><td class="right">${u.dispatches}</td><td class="right">${u.completed}</td><td class="right">${u.cancelled}</td><td class="right">${fmtNum(u.distanceKm, 1)} km</td></tr>`).join('')}
          </tbody></table></div></div>
        <div class="card"><div class="card-head"><h3>${icon('hospital', 'icon-sm')} Hospital capacity</h3><span class="small muted">${hs.operational} operational · ${hs.full} full · ${fmtNum(hs.occupancyPercent, 1)}% occupied</span></div>
          <div class="cap-list">${[...hs.hospitals].sort((a, c) => c.occupancyPercent - a.occupancyPercent).map((h) => `<div class="cap-row">
            <div class="cap-name"><span>${esc(h.name)}</span> ${sampleBadge(h.sample)}</div>
            <div class="bar"><span class="bar-fill ${h.occupancyPercent >= 100 ? 'red' : h.occupancyPercent >= 80 ? 'amber' : 'green'}" style="width:${Math.min(100, h.occupancyPercent)}%"></span></div>
            <div class="cap-num small">${h.availableCapacity}/${h.totalCapacity} free · ${statusBadge(h.availability)}</div></div>`).join('')}</div></div>
      </div>`;

    if (!chartDefaults()) return;
    const C = window.Chart;
    const types = Object.keys(tr.series);
    charts.push(new C(document.getElementById('rTrend'), {
      type: 'bar',
      data: { labels: tr.labels.map((l) => l.slice(5)), datasets: types.map((t) => ({ label: t, data: tr.series[t], backgroundColor: TYPE_COLORS[t], borderRadius: 4, stack: 's' })) },
      options: { scales: { x: { stacked: true, grid: { display: false } }, y: { stacked: true, beginAtZero: true, ticks: { precision: 0 } } } },
    }));
    const doughnut = (id, obj, colors) => charts.push(new C(document.getElementById(id), {
      type: 'doughnut',
      data: { labels: Object.keys(obj), datasets: [{ data: Object.values(obj), backgroundColor: Object.keys(obj).map((k) => colors[k] || '#64748b'), borderColor: '#151F30', borderWidth: 3 }] },
      options: { cutout: '64%', plugins: { legend: { position: 'bottom' } } },
    }));
    doughnut('rType', b.byType, TYPE_COLORS);
    charts.push(new C(document.getElementById('rSev'), {
      type: 'bar',
      data: { labels: Object.keys(b.bySeverity), datasets: [{ data: Object.values(b.bySeverity), backgroundColor: Object.keys(b.bySeverity).map((k) => SEVERITY_COLORS[k]), borderRadius: 6 }] },
      options: { indexAxis: 'y', plugins: { legend: { display: false } }, scales: { x: { beginAtZero: true, ticks: { precision: 0 } }, y: { grid: { display: false } } } },
    }));
    doughnut('rStatus', b.byStatus, STATUS_COLORS);
    charts.push(new C(document.getElementById('rMonth'), {
      type: 'line',
      data: { labels: tr.monthly.map((m) => m.month), datasets: [{ label: 'Emergencies', data: tr.monthly.map((m) => m.count), borderColor: '#3B82F6', backgroundColor: 'rgba(59,130,246,0.15)', fill: true, tension: 0.35, pointRadius: 4 }] },
      options: { plugins: { legend: { display: false } }, scales: { y: { beginAtZero: true, ticks: { precision: 0 } }, x: { grid: { display: false } } } },
    }));
  };

  el.querySelectorAll('[data-source] button').forEach((btn) => btn.onclick = () => {
    state.source = btn.dataset.v;
    el.querySelectorAll('[data-source] button').forEach((x) => x.classList.toggle('active', x === btn));
    load();
  });
  el.querySelector('[name=days]').onchange = (e) => { state.days = Number(e.target.value); load(); };
  el.querySelector('[data-print]').onclick = () => window.print();
  await load();
  return destroyCharts;
}

function kpi(label, value, ic, cls, sub) {
  return `<div class="card kpi ${cls}"><div class="kpi-icon">${icon(ic)}</div><div><div class="kpi-value">${value}</div><div class="kpi-label">${esc(label)}</div>${sub ? `<div class="kpi-sub">${esc(sub)}</div>` : ''}</div></div>`;
}

export default { id: 'reports', title: 'Reports & Analytics', navLabel: 'Reports & Analytics', subtitle: 'Operational statistics', icon: 'chart-column', render };
