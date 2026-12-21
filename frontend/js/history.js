// Emergency History - closed (Completed / Cancelled) emergencies kept in a singly linked list, newest first.
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtDateTime, fmtDuration, severityBadge, statusBadge, typeIcon, sampleBadge, renderTable, renderPagination,
  algoNote, SORT_ALGOS, debounce, loadingHtml, errorHtml, emptyHtml,
} from './components.js';
import { openEmergencyDetail } from './emergencies.js';

function dayStart(v) { return v ? Math.floor(new Date(v + 'T00:00:00').getTime() / 1000) : ''; }
function dayEnd(v) { return v ? Math.floor(new Date(v + 'T23:59:59').getTime() / 1000) : ''; }

async function render(el, params) {
  const state = { q: params.q || '', type: '', severity: '', status: '', source: 'all', from: '', to: '', sort: 'completedAt', order: 'desc', algo: 'merge', page: 1, pageSize: 15 };
  el.innerHTML = `<div class="page-head"><div><h2>Emergency history</h2>
      <p>Completed and cancelled emergencies. The history is a singly linked list (newest closure at the head); searching walks the list with linear search.</p></div></div>
    <div class="card">
      <div class="toolbar">
        <div class="input-wrap"><span class="lead">${icon('search', 'icon-sm')}</span><input class="input with-icon" name="q" placeholder="Search ID, caller, location, vehicle" value="${esc(state.q)}"></div>
        <select class="select" name="type"><option value="">All types</option><option>Medical</option><option>Fire</option><option>Police</option></select>
        <select class="select" name="severity"><option value="">All severities</option><option>Critical</option><option>High</option><option>Medium</option><option>Low</option></select>
        <select class="select" name="status"><option value="">Completed + Cancelled</option><option>Completed</option><option>Cancelled</option></select>
        <select class="select" name="source"><option value="all">All records</option><option value="operational">Operational only</option><option value="sample">Sample only</option></select>
        <input class="input" type="date" name="from" title="Registered from" style="width:150px">
        <input class="input" type="date" name="to" title="Registered to" style="width:150px">
        <select class="select" name="algo">${SORT_ALGOS.map(([v, l]) => `<option value="${v}">${l}</option>`).join('')}</select>
      </div>
      <div class="algo-note" id="algo"></div>
      <div id="table">${loadingHtml()}</div><div id="pager"></div>
    </div>`;
  const tableEl = el.querySelector('#table');
  const load = async () => {
    try {
      const res = await api.get('/api/history', {
        q: state.q, type: state.type, severity: state.severity, status: state.status, source: state.source,
        from: dayStart(state.from), to: dayEnd(state.to), sort: state.sort, order: state.order, algo: state.algo, page: state.page, pageSize: state.pageSize,
      });
      el.querySelector('#algo').innerHTML = `${algoNote(res)} <span class="faint">· ${res.historyLength} node(s) in the history list</span>`;
      renderTable(tableEl, [
        { key: 'id', label: 'ID', sortable: true, render: (e) => `<span class="code-pill">${esc(e.code)}</span>` },
        { key: 'type', label: 'Type', sortable: true, render: (e) => `<div class="cell-flex">${typeIcon(e.type, true)}${esc(e.type)}</div>` },
        { key: 'severity', label: 'Severity', sortable: true, render: (e) => severityBadge(e.severity) },
        { key: 'caller', label: 'Caller', render: (e) => `${esc(e.callerName)} ${sampleBadge(e.sample)}` },
        { key: 'location', label: 'Location', sortable: true, render: (e) => esc(e.locationName) },
        { key: 'vehicle', label: 'Unit', render: (e) => esc(e.vehicleCode || '-') },
        { key: 'status', label: 'Outcome', sortable: true, render: (e) => `${statusBadge(e.status)}${e.closeReason ? `<div class="cell-sub" title="${esc(e.closeReason)}">${esc(e.closeReason.slice(0, 40))}${e.closeReason.length > 40 ? '...' : ''}</div>` : ''}` },
        { key: 'createdAt', label: 'Registered', sortable: true, render: (e) => `<span class="nowrap small">${fmtDateTime(e.createdAt)}</span>` },
        { key: 'completedAt', label: 'Closed', sortable: true, render: (e) => `<span class="nowrap small">${fmtDateTime(e.completedAt)}</span><div class="cell-sub">${fmtDuration(e.completedAt - e.createdAt)} total</div>` },
      ], res.items, {
        sort: { field: state.sort, order: state.order },
        onSort: (f) => { state.order = state.sort === f && state.order === 'asc' ? 'desc' : 'asc'; state.sort = f; load(); },
        onRowClick: (e) => openEmergencyDetail(e.id, load),
        empty: emptyHtml('No history records', 'Closed emergencies appear here once a dispatch is completed or an emergency is cancelled.', 'history'),
      });
      renderPagination(el.querySelector('#pager'), { page: state.page, pageSize: state.pageSize, total: res.total }, (p) => { state.page = p; load(); });
    } catch (err) { tableEl.innerHTML = errorHtml(err); }
  };
  const tb = el.querySelector('.toolbar');
  tb.querySelector('[name=q]').addEventListener('input', debounce((e) => { state.q = e.target.value.trim(); state.page = 1; load(); }, 300));
  ['type', 'severity', 'status', 'source', 'from', 'to', 'algo'].forEach((n) => tb.querySelector(`[name=${n}]`).addEventListener('change', (e) => { state[n] = e.target.value; state.page = 1; load(); }));
  await load();
}

export default { id: 'history', title: 'Emergency History', navLabel: 'Emergency History', subtitle: 'Completed and cancelled emergencies', icon: 'history', render };
