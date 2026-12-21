// City Map - interactive SVG of the simulated Islamabad road graph (adjacency list on the backend).
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtNum, statusBadge, severityBadge, loadingHtml, errorHtml, toast, toastError, confirmDialog,
} from './components.js';
import { getNetwork, dataChanged } from './store.js';

const VEH_COLORS = { Ambulance: '#38bdf8', 'Fire Truck': '#f97316', 'Police Vehicle': '#a78bfa' };
const CAT_COLORS = { Commercial: '#3B82F6', Residential: '#64748b', Landmark: '#F59E0B', Interchange: '#22C55E', Institutional: '#a78bfa', Industrial: '#f97316' };

async function render(el) {
  el.innerHTML = `<div class="page-head"><div><h2>City map</h2>
      <p>A simulated road network of Islamabad sectors (not live GPS). Roads are weighted edges in an adjacency-list graph; routes use Dijkstra's algorithm, traversals use BFS (queue) and DFS (stack).</p></div>
      <div class="actions"><button class="btn btn-outline" data-refresh>${icon('refresh-cw', 'icon-sm')}Refresh</button></div></div>
    <div class="map-layout">
      <div class="card map-card">
        <div class="map-toolbar">
          <div class="legend-inline">
            <span><i class="lg-dot" style="background:#ef4444"></i>Open emergency</span>
            <span><i class="lg-dot" style="background:${VEH_COLORS.Ambulance}"></i>Ambulance</span>
            <span><i class="lg-dot" style="background:${VEH_COLORS['Fire Truck']}"></i>Fire truck</span>
            <span><i class="lg-dot" style="background:${VEH_COLORS['Police Vehicle']}"></i>Police</span>
            <span><i class="lg-sq"></i>Hospital</span>
            <span><i class="lg-line closed"></i>Closed road</span>
            <span><i class="lg-line route"></i>Highlighted route</span>
          </div>
          <label class="check small"><input type="checkbox" data-labels checked> Labels</label>
          <label class="check small"><input type="checkbox" data-dist> Distances</label>
        </div>
        <div class="map-wrap" id="map">${loadingHtml('Loading city network...')}</div>
        <div class="map-status small muted" id="mapStatus"></div>
      </div>
      <div class="map-side">
        <div class="card pad"><h3 class="card-title">${icon('route', 'icon-sm')} Route planner</h3>
          <div class="field"><label>From</label><select class="select" name="from"></select></div>
          <div class="field"><label>To</label><select class="select" name="to"></select></div>
          <div class="row" style="gap:8px"><button class="btn btn-primary btn-sm" data-route>${icon('navigation', 'icon-sm')}Find shortest path</button><button class="btn btn-ghost btn-sm" data-clear>Clear</button></div>
          <div id="routeOut" class="mt-2"></div></div>
        <div class="card pad"><h3 class="card-title">${icon('git-fork', 'icon-sm')} Graph traversal</h3>
          <div class="row" style="gap:8px"><select class="select" name="start"></select>
            <div class="segmented" data-mode><button data-v="bfs" class="active">BFS</button><button data-v="dfs">DFS</button></div></div>
          <button class="btn btn-outline btn-sm mt-2" data-trav>${icon('play', 'icon-sm')}Run traversal</button>
          <div id="travOut" class="mt-2"></div></div>
        <div class="card pad"><h3 class="card-title">${icon('radio', 'icon-sm')} Active dispatch routes</h3><div id="active"></div></div>
        <div class="card pad" id="nodeCard"><h3 class="card-title">${icon('map-pin', 'icon-sm')} Location details</h3><p class="small muted">Click a location on the map.</p></div>
      </div>
    </div>`;

  let net = null;
  let highlight = { roads: new Set(), nodes: [], kind: '' };
  let travOrder = null;
  let selectedNode = null;
  let mode = 'bfs';
  const mapEl = el.querySelector('#map');

  const load = async () => {
    try {
      net = await api.get('/api/city/network');
      const opts = net.locations.map((l) => `<option value="${esc(l.id)}">${esc(l.name)}</option>`).join('');
      ['from', 'to', 'start'].forEach((n) => {
        const s = el.querySelector(`[name=${n}]`); const prev = s.value; s.innerHTML = opts;
        if (prev) s.value = prev;
      });
      if (!el.querySelector('[name=start]').dataset.init) { el.querySelector('[name=start]').value = 'BLUE_AREA'; el.querySelector('[name=start]').dataset.init = '1'; el.querySelector('[name=to]').selectedIndex = Math.min(5, net.locations.length - 1); }
      drawMap();
      drawActive();
      if (selectedNode) drawNode(selectedNode);
      el.querySelector('#mapStatus').innerHTML = `${net.graph.vertices} locations · ${net.graph.edges} open roads · ${net.roads.filter((r) => r.closed).length} closed · ${net.graph.components} connected component${net.graph.components === 1 ? '' : 's'}`;
    } catch (err) { mapEl.innerHTML = errorHtml(err); }
  };

  const loc = (id) => net.locations.find((l) => l.id === id);

  function drawMap() {
    const showLabels = el.querySelector('[data-labels]').checked;
    const showDist = el.querySelector('[data-dist]').checked;
    const roads = net.roads.map((r) => {
      const a = loc(r.from); const b = loc(r.to);
      if (!a || !b) return '';
      const hl = highlight.roads.has(r.id);
      const mx = (a.x + b.x) / 2; const my = (a.y + b.y) / 2;
      return `<g class="road ${r.closed ? 'closed' : ''} ${hl ? 'hl ' + highlight.kind : ''}" data-road="${r.id}">
        <line x1="${a.x}" y1="${a.y}" x2="${b.x}" y2="${b.y}" class="road-hit"></line>
        <line x1="${a.x}" y1="${a.y}" x2="${b.x}" y2="${b.y}" class="road-line"></line>
        ${showDist || hl ? `<text x="${mx}" y="${my - 6}" class="road-label">${fmtNum(r.distanceKm, 1)} km</text>` : ''}
        <title>${esc(r.name)} · ${fmtNum(r.distanceKm, 1)} km${r.closed ? ' · CLOSED' : ''} (click to ${r.closed ? 'open' : 'close'})</title></g>`;
    }).join('');

    const byLoc = (arr) => arr.reduce((m, x) => { (m[x.location] = m[x.location] || []).push(x); return m; }, {});
    const vehAt = byLoc(net.vehicles); const emAt = byLoc(net.emergencies); const hospAt = byLoc(net.hospitals);
    const nodes = net.locations.map((l) => {
      const ems = emAt[l.id] || []; const vs = vehAt[l.id] || []; const hs = hospAt[l.id] || [];
      const trIdx = travOrder ? travOrder.indexOf(l.id) : -1;
      const onRoute = highlight.nodes.includes(l.id);
      const vehDots = vs.slice(0, 6).map((v, i) => {
        const ang = (-Math.PI / 2) + (i - (Math.min(vs.length, 6) - 1) / 2) * 0.55;
        const cx = l.x + Math.cos(ang) * 20; const cy = l.y + Math.sin(ang) * 20 - 2;
        return `<circle cx="${cx.toFixed(1)}" cy="${cy.toFixed(1)}" r="4.5" fill="${VEH_COLORS[v.type]}" class="veh ${v.status.toLowerCase()}"><title>${esc(v.code)} · ${esc(v.status)}</title></circle>`;
      }).join('');
      const hosp = hs.length ? `<g class="hosp"><rect x="${l.x + 12}" y="${l.y + 6}" width="14" height="14" rx="3"></rect><text x="${l.x + 19}" y="${l.y + 16.5}">H</text><title>${hs.map((h) => esc(`${h.name} (${h.availability}, ${h.availableCapacity} free)`)).join('\n')}</title></g>` : '';
      const em = ems.length ? `<circle cx="${l.x}" cy="${l.y}" r="17" class="em-ring ${ems.some((e) => e.severity === 'Critical') ? 'critical' : ''}"></circle>` : '';
      return `<g class="node ${selectedNode === l.id ? 'selected' : ''} ${onRoute ? 'on-route' : ''} ${trIdx >= 0 ? 'visited' : ''}" data-node="${esc(l.id)}" tabindex="0">
        ${em}
        <circle cx="${l.x}" cy="${l.y}" r="10" class="node-dot" style="--cat:${CAT_COLORS[l.category] || '#64748b'}"></circle>
        ${trIdx >= 0 ? `<text x="${l.x}" y="${l.y + 4}" class="trav-num">${trIdx + 1}</text>` : ''}
        ${vehDots}${hosp}
        ${showLabels ? `<text x="${l.x}" y="${l.y + 30}" class="node-label">${esc(l.name)}</text>` : ''}
        <title>${esc(l.name)} (${esc(l.id)})${ems.length ? ` · ${ems.length} open emergenc${ems.length === 1 ? 'y' : 'ies'}` : ''}</title></g>`;
    }).join('');

    mapEl.innerHTML = `<svg viewBox="0 0 1000 620" class="city-svg" role="img" aria-label="Simulated city road network">
      <defs><pattern id="grid" width="40" height="40" patternUnits="userSpaceOnUse"><path d="M 40 0 L 0 0 0 40" fill="none" stroke="rgba(148,163,184,0.06)" stroke-width="1"/></pattern></defs>
      <rect width="1000" height="620" fill="url(#grid)"></rect>
      <g class="roads">${roads}</g><g class="nodes">${nodes}</g></svg>`;
  }

  function drawActive() {
    const box = el.querySelector('#active');
    if (!net.activeDispatches.length) { box.innerHTML = '<p class="small muted">No units are currently dispatched.</p>'; return; }
    box.innerHTML = net.activeDispatches.map((d) => `<button class="list-row btn-reset" data-disp="${d.id}">
      <span class="lr-main"><b>${esc(d.vehicle ? d.vehicle.code : '-')}</b> → ${esc(d.emergency ? d.emergency.code : '-')} ${d.emergency ? severityBadge(d.emergency.severity) : ''}</span>
      <span class="lr-sub">${esc(d.startLocationName)} → ${esc(d.emergency ? d.emergency.locationName : '')} · ${fmtNum(d.sceneRoute.distanceKm, 1)} km · ${statusBadge(d.status)}</span></button>`).join('');
  }

  function drawNode(id) {
    const l = loc(id);
    if (!l) return;
    const roads = net.roads.filter((r) => r.from === id || r.to === id);
    const vs = net.vehicles.filter((v) => v.location === id);
    const ems = net.emergencies.filter((e) => e.location === id);
    const hs = net.hospitals.filter((h) => h.location === id);
    el.querySelector('#nodeCard').innerHTML = `<h3 class="card-title">${icon('map-pin', 'icon-sm')} ${esc(l.name)}</h3>
      <p class="small muted">${esc(l.id)} · ${esc(l.category)}${l.description ? ` · ${esc(l.description)}` : ''}</p>
      ${ems.length ? `<div class="section-title">Open emergencies</div>${ems.map((e) => `<div class="small">${esc(e.code)} ${severityBadge(e.severity)} ${statusBadge(e.status)}</div>`).join('')}` : ''}
      ${vs.length ? `<div class="section-title">Vehicles here</div><div class="row wrap" style="gap:6px">${vs.map((v) => `<span class="tag" style="border-color:${VEH_COLORS[v.type]}">${esc(v.code)} · ${esc(v.status)}</span>`).join('')}</div>` : ''}
      ${hs.length ? `<div class="section-title">Hospitals</div>${hs.map((h) => `<div class="small">${esc(h.name)} · ${esc(h.availability)} (${h.availableCapacity} free)</div>`).join('')}` : ''}
      <div class="section-title">Connected roads (${roads.length})</div>
      ${roads.map((r) => `<div class="road-row"><span class="small">${esc(r.name)}<span class="faint"> · ${esc(r.from === id ? r.to : r.from)} · ${fmtNum(r.distanceKm, 1)} km</span></span>
        <button class="btn btn-xs ${r.closed ? 'btn-success' : 'btn-outline'}" data-toggle="${r.id}">${r.closed ? 'Re-open' : 'Close'}</button></div>`).join('')}
      <div class="row mt-2" style="gap:8px"><button class="btn btn-xs btn-outline" data-set="from">Set as start</button><button class="btn btn-xs btn-outline" data-set="to">Set as destination</button></div>`;
  }

  async function toggleRoad(roadId) {
    const r = net.roads.find((x) => x.id === roadId);
    if (!r) return;
    const closing = !r.closed;
    const ok = await confirmDialog({
      title: `${closing ? 'Close' : 'Re-open'} ${esc(r.name)}?`,
      message: closing ? 'The road is removed from the graph. Route recommendations will avoid it until it is re-opened.' : 'The road is added back to the graph and can be used for routing again.',
      confirmLabel: closing ? 'Close road' : 'Re-open road', danger: closing,
    });
    if (!ok) return;
    try {
      const res = await api.put(`/api/city/roads/${roadId}`, { closed: closing });
      toast(closing ? 'warning' : 'success', closing ? 'Road closed' : 'Road re-opened', `${r.name}. The network now has ${res.components} connected component${res.components === 1 ? '' : 's'}.`);
      await getNetwork(true);
      dataChanged();
      await load();
    } catch (err) { toastError(err); }
  }

  mapEl.addEventListener('click', (ev) => {
    const n = ev.target.closest('[data-node]');
    if (n) { selectedNode = n.dataset.node; drawMap(); drawNode(selectedNode); return; }
    const r = ev.target.closest('[data-road]');
    if (r) toggleRoad(Number(r.dataset.road));
  });
  mapEl.addEventListener('keydown', (ev) => {
    const n = ev.target.closest('[data-node]');
    if (n && (ev.key === 'Enter' || ev.key === ' ')) { ev.preventDefault(); selectedNode = n.dataset.node; drawMap(); drawNode(selectedNode); }
  });
  el.querySelector('#nodeCard').addEventListener('click', (ev) => {
    const t = ev.target.closest('[data-toggle]');
    if (t) return toggleRoad(Number(t.dataset.toggle));
    const s = ev.target.closest('[data-set]');
    if (s && selectedNode) el.querySelector(`[name=${s.dataset.set}]`).value = selectedNode;
  });
  el.querySelector('#active').addEventListener('click', (ev) => {
    const b = ev.target.closest('[data-disp]');
    if (!b) return;
    const d = net.activeDispatches.find((x) => x.id === Number(b.dataset.disp));
    highlight = { roads: new Set([...d.sceneRoute.roadIds, ...(d.hospitalRoute ? d.hospitalRoute.roadIds : [])]), nodes: [...d.sceneRoute.path, ...(d.hospitalRoute ? d.hospitalRoute.path : [])], kind: 'dispatch' };
    travOrder = null;
    el.querySelectorAll('#active [data-disp]').forEach((x) => x.classList.toggle('active', x === b));
    drawMap();
  });
  el.querySelector('[data-route]').onclick = async () => {
    const from = el.querySelector('[name=from]').value; const to = el.querySelector('[name=to]').value;
    const out = el.querySelector('#routeOut');
    if (from === to) { out.innerHTML = '<div class="form-alert warn small">Choose two different locations.</div>'; return; }
    try {
      const r = await api.post('/api/city/route', { from, to });
      travOrder = null;
      if (!r.found) {
        highlight = { roads: new Set(), nodes: [], kind: '' };
        out.innerHTML = `<div class="form-alert error small">${icon('circle-x', 'icon-sm')}<div>${esc(r.message)}</div></div>`;
      } else {
        highlight = { roads: new Set(r.roadIds), nodes: r.path, kind: 'route' };
        out.innerHTML = `<div class="route-result"><div class="rr-dist"><span>${fmtNum(r.distanceKm, 2)}</span> km</div>
          <div class="small">${r.pathNames.map(esc).join(' → ')}</div>
          <div class="eta-grid">${Object.entries(r.etaMinutes).map(([t, m]) => `<div><span class="tiny faint">${esc(t)}</span><b>~${fmtNum(m, 1)} min</b></div>`).join('')}</div>
          <div class="tiny faint">${esc(r.algorithm)} · ${r.verticesSettled} vertices settled · ETA from configured simulation speeds (estimate only)</div></div>`;
      }
      drawMap();
    } catch (err) { toastError(err); }
  };
  el.querySelector('[data-clear]').onclick = () => {
    highlight = { roads: new Set(), nodes: [], kind: '' }; travOrder = null;
    el.querySelector('#routeOut').innerHTML = ''; el.querySelector('#travOut').innerHTML = '';
    el.querySelectorAll('#active [data-disp]').forEach((x) => x.classList.remove('active'));
    drawMap();
  };
  el.querySelectorAll('[data-mode] button').forEach((b) => b.onclick = () => {
    mode = b.dataset.v;
    el.querySelectorAll('[data-mode] button').forEach((x) => x.classList.toggle('active', x === b));
  });
  let animTimer = null;
  el.querySelector('[data-trav]').onclick = async () => {
    const start = el.querySelector('[name=start]').value;
    try {
      const r = await api.get('/api/city/traverse', { start, mode });
      highlight = { roads: new Set(), nodes: [], kind: '' };
      clearInterval(animTimer);
      let shown = 0;
      travOrder = [];
      el.querySelector('#travOut').innerHTML = `<div class="small"><b>${r.mode.toUpperCase()}</b> using a ${esc(r.structure)} · reached ${r.reachable} of ${r.totalLocations} locations</div>
        <ol class="trav-list">${r.order.map((id, i) => `<li>${esc(id)}${r.hops ? ` <span class="faint">(${r.hops[i]} hop${r.hops[i] === 1 ? '' : 's'})</span>` : ''}</li>`).join('')}</ol>
        ${r.reachable < r.totalLocations ? '<div class="form-alert warn small">Some locations are unreachable because of closed roads.</div>' : ''}`;
      animTimer = setInterval(() => {
        if (shown >= r.order.length) { clearInterval(animTimer); return; }
        travOrder = r.order.slice(0, ++shown);
        drawMap();
      }, 220);
    } catch (err) { toastError(err); }
  };
  el.querySelector('[data-labels]').onchange = () => net && drawMap();
  el.querySelector('[data-dist]').onchange = () => net && drawMap();
  el.querySelector('[data-refresh]').onclick = load;
  await load();
  return () => clearInterval(animTimer);
}

export default { id: 'map', title: 'City Map', subtitle: 'Simulated road network and live unit positions', icon: 'map', render };
