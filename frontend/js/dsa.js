// Data Structures overview - live statistics from the custom C++ structures behind every feature.
import { api } from './api.js';
import { icon } from './icons.js';
import { esc, fmtNum, loadingHtml, errorHtml, toastError, withBusy } from './components.js';

async function render(el) {
  el.innerHTML = `<div class="page-head"><div><h2>Data structures &amp; algorithms</h2>
      <p>Every structure below is implemented from scratch in C++ (<code>backend/include/dsa/</code>) and is the live store behind a feature. Values are read from the running server.</p></div>
      <div class="actions"><button class="btn btn-outline" data-refresh>${icon('refresh-cw', 'icon-sm')}Refresh</button></div></div>
    <div class="grid grid-2 mb-3">
      <div class="card pad"><h3 class="card-title">${icon('search', 'icon-sm')} Searching: linear vs binary</h3>
        <p class="small muted">Look up one emergency ID with linear search over the unsorted hash-table values and with binary search over the BST's sorted inorder sequence.</p>
        <div class="row" style="gap:8px"><input class="input" name="sid" placeholder="EM-1005" value="EM-1008" style="max-width:180px"><button class="btn btn-primary btn-sm" data-search>${icon('play', 'icon-sm')}Compare</button></div>
        <div id="searchOut" class="mt-2"></div></div>
      <div class="card pad"><h3 class="card-title">${icon('arrow-up-down', 'icon-sm')} Sorting benchmark</h3>
        <p class="small muted">Runs all six custom sorting algorithms on a copy of the current emergency records.</p>
        <div class="row" style="gap:8px"><select class="select" name="sfield" style="max-width:200px"><option value="severity">By severity</option><option value="createdAt">By registration time</option><option value="id">By ID</option><option value="status">By status</option></select>
          <button class="btn btn-primary btn-sm" data-bench data-busy="Running...">${icon('play', 'icon-sm')}Run benchmark</button></div>
        <div id="benchOut" class="mt-2"></div></div>
    </div>
    <div id="overview">${loadingHtml()}</div>`;

  const load = async () => {
    const box = el.querySelector('#overview');
    try {
      const d = await api.get('/api/dsa/overview');
      box.innerHTML = `<div class="dsa-grid">
        ${panel('Hash table', 'hash', d.hashTable, `
          ${stats([['Entries', d.hashTable.size], ['Buckets', d.hashTable.buckets], ['Load factor', fmtNum(d.hashTable.loadFactor, 2)], ['Collisions', d.hashTable.collisions], ['Longest chain', d.hashTable.longestChain], ['Used buckets', d.hashTable.usedBuckets]])}
          <div class="tiny faint mb-1">Separate chaining · chain length per bucket (first ${d.hashTable.chainLengths.length})</div>
          <div class="bucket-strip">${d.hashTable.chainLengths.map((c, i) => `<span class="b${Math.min(c, 3)}" title="bucket ${i}: ${c} item(s)">${c || ''}</span>`).join('')}</div>`)}
        ${panel('Binary search tree', 'binary', d.bst, `
          ${stats([['Nodes', d.bst.size], ['Height', d.bst.height]])}
          ${seq('Inorder (sorted)', d.bst.inorder)}${seq('Preorder', d.bst.preorder)}${seq('Postorder', d.bst.postorder)}`)}
        ${panel('AVL tree', 'git-fork', d.avl, `
          ${stats([['Nodes', d.avl.size], ['Height', d.avl.height], ['Rotations', d.avl.rotations], ['Root balance', d.avl.rootBalance], ['Balanced', d.avl.balanced ? 'Yes' : 'No']])}
          <div class="tiny faint mb-1">Level-order view (code · balance factor)</div>${avlLevels(d.avl.nodes)}`)}
        ${panel('Priority queue (binary heap)', 'list-ordered', d.priorityQueue, `
          ${stats([['Pending', d.priorityQueue.size]])}
          ${d.priorityQueue.heapArray.length ? `<div class="tiny faint mb-1">Heap array</div><div class="heap-cells">${d.priorityQueue.heapArray.map((c, i) => `<span><i>${i}</i>${esc(c)}</span>`).join('')}</div>${seq('Service order (extract-max)', d.priorityQueue.serviceOrder)}` : '<p class="small muted">Empty: no pending emergencies.</p>'}`)}
        ${panel('Queue (FIFO)', 'layers', d.queue, d.queue.order.length ? seq('Front → rear', d.queue.order) : '<p class="small muted">Empty.</p>')}
        ${panel('Circular queue', 'refresh-cw', d.circularQueue, Object.entries(d.circularQueue.rotations).map(([t, o]) => seq(t, o)).join(''))}
        ${panel('Stack', 'square-stack', d.stack, `
          ${stats([['Audit entries', d.stack.auditSize], ['Undo actions', d.stack.undoSize]])}
          <div class="tiny faint mb-1">Audit stack (top first)</div>
          <div class="stack-view">${d.stack.auditTop.map((a) => `<div>${esc(a.summary)} <span class="faint">· ${esc(a.actor)}</span></div>`).join('') || '<div class="faint">empty</div>'}</div>
          ${d.stack.undoTop.length ? seq('Undo stack (top first)', d.stack.undoTop) : ''}`)}
        ${panel('Linked list', 'boxes', d.linkedList, `
          ${stats([['History nodes', d.linkedList.historyLength], ['Dispatch records', d.linkedList.dispatchRecords]])}
          ${seq('History head → ...', d.linkedList.historyHead, true)}${seq('Dispatch list head → ...', d.linkedList.dispatchHead, true)}`)}
        ${panel('Graph (adjacency list)', 'network', d.graph, `
          ${stats([['Vertices', d.graph.vertices], ['Edges', d.graph.edges], ['Components', d.graph.components]])}
          <pre class="adjacency">${d.graph.adjacency.map(esc).join('\n')}</pre>`, 'span-2')}
      </div>
      <div class="card pad mt-3"><h3 class="card-title">${icon('cpu', 'icon-sm')} Complexity reference</h3>
        <div class="table-wrap"><table class="data-table compact"><thead><tr><th>Structure / algorithm</th><th>Operation</th><th>Average</th><th>Worst</th><th>Used for</th></tr></thead><tbody>
        ${[
          ['Hash table', 'insert / search / delete', 'O(1)', 'O(n)', 'emergency, hospital, admin and session lookup'],
          ['BST', 'insert / search', 'O(log n)', 'O(n)', 'ordered emergency ID index'],
          ['AVL tree', 'insert / search / delete', 'O(log n)', 'O(log n)', 'vehicle master index'],
          ['Binary heap', 'insert / extract', 'O(log n)', 'O(log n)', 'triage, Dijkstra frontier'],
          ['Queue / circular queue', 'enqueue / dequeue', 'O(1)', 'O(1)', 'FIFO requests, BFS, round-robin'],
          ['Stack', 'push / pop', 'O(1)', 'O(1)', 'audit log, undo, DFS'],
          ['Linked list', 'insert front / traverse', 'O(1) / O(n)', 'O(n)', 'history, dispatch records, adjacency lists'],
          ['Dijkstra (binary heap)', 'shortest path', 'O((V+E) log V)', 'O((V+E) log V)', 'vehicle and hospital routing'],
          ['BFS / DFS', 'traversal', 'O(V+E)', 'O(V+E)', 'reachability, map traversal'],
          ['Merge / heap sort', 'sort', 'O(n log n)', 'O(n log n)', 'list sorting (selectable)'],
          ['Quick sort', 'sort', 'O(n log n)', 'O(n²)', 'list sorting (selectable)'],
          ['Bubble / selection / insertion', 'sort', 'O(n²)', 'O(n²)', 'small lists, candidate ranking'],
          ['Binary search', 'search sorted array', 'O(log n)', 'O(log n)', 'exact EM-#### lookups'],
          ['Linear search', 'search', 'O(n)', 'O(n)', 'free-text search'],
        ].map((r) => `<tr>${r.map((c, i) => `<td class="${i === 0 ? 'cell-main' : 'small'}">${esc(c)}</td>`).join('')}</tr>`).join('')}
        </tbody></table></div></div>`;
    } catch (err) { box.innerHTML = errorHtml(err); }
  };

  el.querySelector('[data-search]').onclick = async () => {
    const out = el.querySelector('#searchOut');
    try {
      const r = await api.get('/api/dsa/search', { id: el.querySelector('[name=sid]').value.trim() });
      const max = Math.max(r.linear.comparisons, r.binary.comparisons, 1);
      out.innerHTML = `<div class="small mb-1"><b>${esc(r.code)}</b> ${r.found ? `found among ${r.records} records` : `not found (${r.records} records searched)`}</div>
        <div class="cmp-row"><span>Linear</span><div class="bar"><span class="bar-fill amber" style="width:${(r.linear.comparisons / max) * 100}%"></span></div><b>${r.linear.comparisons}</b></div>
        <div class="cmp-row"><span>Binary</span><div class="bar"><span class="bar-fill green" style="width:${(r.binary.comparisons / max) * 100}%"></span></div><b>${r.binary.comparisons}</b></div>
        <div class="tiny faint">Comparisons. Linear over ${esc(r.linear.over)}; binary over ${esc(r.binary.over)}. Hash table bucket #${r.hashTable.bucket} gives ${esc(r.hashTable.expectedProbes)} expected access.</div>`;
    } catch (err) { out.innerHTML = `<div class="form-alert error small">${esc(err.fields && err.fields.id ? err.fields.id : err.message)}</div>`; }
  };
  el.querySelector('[data-bench]').onclick = async (ev) => {
    const out = el.querySelector('#benchOut');
    await withBusy(ev.currentTarget, async () => {
      try {
        const r = await api.post('/api/dsa/sort-benchmark', { field: el.querySelector('[name=sfield]').value });
        const max = Math.max(...r.results.map((x) => x.comparisons), 1);
        out.innerHTML = `<div class="tiny faint mb-1">${r.records} records sorted by ${esc(r.field)}</div>
          <table class="data-table compact"><thead><tr><th>Algorithm</th><th>Comparisons</th><th class="right">Moves</th><th class="right">Time</th><th>OK</th></tr></thead><tbody>
          ${r.results.map((x) => `<tr><td class="cell-main">${esc(x.algorithm)}</td><td><div class="cmp-inline"><div class="bar"><span class="bar-fill" style="width:${(x.comparisons / max) * 100}%"></span></div>${x.comparisons}</div></td><td class="right">${x.moves}</td><td class="right">${x.microseconds} µs</td><td>${x.sorted ? icon('check', 'icon-sm ok') : icon('x', 'icon-sm')}</td></tr>`).join('')}
          </tbody></table>`;
      } catch (err) { toastError(err); }
    });
  };
  el.querySelector('[data-refresh]').onclick = load;
  await load();
}

function panel(title, ic, d, inner, cls = '') {
  return `<div class="card dsa-card ${cls}"><div class="dsa-head"><div class="dsa-icon">${icon(ic)}</div><div><h3>${esc(title)}</h3><p class="tiny faint"><code>${esc(d.file)}</code></p></div></div>
    <p class="small dsa-use">${esc(d.usedFor)}</p>${inner}</div>`;
}
function stats(pairs) {
  return `<div class="dsa-stats">${pairs.map(([k, v]) => `<div><span>${esc(String(v))}</span><small>${esc(k)}</small></div>`).join('')}</div>`;
}
function seq(label, items, linked = false) {
  if (!items || !items.length) return '';
  return `<div class="tiny faint mt-1 mb-1">${esc(label)}</div><div class="seq ${linked ? 'linked' : ''}">${items.map((x) => `<span>${esc(String(x))}</span>`).join('')}${linked ? '<span class="null">null</span>' : ''}</div>`;
}
function avlLevels(nodes) {
  const levels = {};
  nodes.forEach((n) => { (levels[n.depth] = levels[n.depth] || []).push(n); });
  return `<div class="avl-levels">${Object.keys(levels).map((dpt) => `<div class="avl-level">${levels[dpt].map((n) => `<span title="key ${n.key}, height ${n.height}">${esc(n.code || String(n.key))}<i>${n.balance > 0 ? '+' : ''}${n.balance}</i></span>`).join('')}</div>`).join('')}</div>`;
}

export default { id: 'dsa', title: 'Data Structures', navLabel: 'DSA Overview', subtitle: 'Custom C++ structures powering the system', icon: 'cpu', render };
