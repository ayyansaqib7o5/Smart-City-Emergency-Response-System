// =============================================================================
//  Application bootstrap, session handling, shell layout and hash router.
// =============================================================================
import { api, setCsrfToken, setUnauthorizedHandler } from './api.js';
import { icon } from './icons.js';
import { esc, h, toast, toastError, openMenu, closeMenus, initials, timeAgo, severityBadge, chartDefaults, $ } from './components.js';
import { store, getNetwork, onDataChanged } from './store.js';
import { renderLogin, renderSetup } from './auth.js';

import dashboard from './dashboard.js';
import emergencies, { openEmergencyDetail } from './emergencies.js';
import dispatch from './dispatch.js';
import vehicles from './vehicles.js';
import hospitals from './hospitals.js';
import cityMap from './city-map.js';
import history from './history.js';
import reports from './reports.js';
import admins from './admins.js';
import dsa from './dsa.js';
import settings from './settings.js';

const PAGES = [dashboard, emergencies, dispatch, vehicles, hospitals, cityMap, history, reports, admins, dsa, settings];
const NAV = [
  { label: 'Operations', items: ['dashboard', 'emergencies', 'dispatch', 'vehicles', 'hospitals', 'map'] },
  { label: 'Records', items: ['history', 'reports'] },
  { label: 'Administration', items: ['admins', 'dsa', 'settings'] },
];

const root = document.getElementById('root');
let currentCleanup = null;
let pollTimer = null;
let clockTimer = null;
let lastActivity = Date.now();
let alerts = [];

// ---------------------------------------------------------------- boot
async function boot() {
  setUnauthorizedHandler(() => sessionExpired());
  chartDefaults();
  try {
    const status = await api.get('/api/auth/status');
    if (status.setupRequired) return showSetup();
    try {
      const me = await api.get('/api/auth/me', null, { silent401: true });
      return startApp(me);
    } catch {
      return showLogin();
    }
  } catch (err) {
    hideBoot();
    root.innerHTML = `<div class="auth-shell single"><section class="auth-panel"><div class="auth-card">
      <div class="auth-card-head"><div class="auth-icon">${icon('triangle-alert', 'icon-lg')}</div><h2>Server unavailable</h2>
      <p>${esc(err.message)}</p></div><button class="btn btn-primary btn-block" data-retry>${icon('refresh-cw', 'icon-sm')}Retry</button></div></section></div>`;
    root.querySelector('[data-retry]').addEventListener('click', () => location.reload());
  }
}

function hideBoot() {
  const b = document.getElementById('boot');
  if (b) { b.style.opacity = '0'; setTimeout(() => b.remove(), 300); }
}

function teardown() {
  if (currentCleanup) { try { currentCleanup(); } catch { /* ignore */ } currentCleanup = null; }
  clearInterval(pollTimer);
  clearInterval(clockTimer);
  closeMenus();
  document.querySelectorAll('.modal-backdrop').forEach((m) => m.remove());
}

function showSetup() {
  teardown();
  hideBoot();
  renderSetup(root, { onDone: () => showLogin() });
}

function showLogin(notice = '') {
  teardown();
  hideBoot();
  store.me = null;
  setCsrfToken(null);
  if (location.hash && location.hash !== '#/login') sessionStorage.setItem('ercs.returnTo', location.hash);
  renderLogin(root, { notice, onSuccess: (res) => startApp(res) });
}

let expiring = false;
function sessionExpired() {
  if (expiring || !store.me) return;
  expiring = true;
  showLogin('Your session has expired or you were signed out. Please sign in again.');
  setTimeout(() => { expiring = false; }, 500);
}

async function logout() {
  try { await api.post('/api/auth/logout', {}); } catch { /* ignore */ }
  sessionStorage.removeItem('ercs.returnTo');
  toast('info', 'Signed out', 'You have been signed out securely.');
  showLogin();
}

// ---------------------------------------------------------------- shell
async function startApp(me) {
  hideBoot();
  store.me = me.admin;
  store.session = me.session;
  setCsrfToken(me.csrfToken);
  try { await getNetwork(true); } catch (err) { toastError(err, 'Could not load the city network'); }
  renderShell();
  const back = sessionStorage.getItem('ercs.returnTo');
  sessionStorage.removeItem('ercs.returnTo');
  if (back && back !== location.hash) location.hash = back;
  else route();
  startPolling();
}

function renderShell() {
  const pagesById = Object.fromEntries(PAGES.map((p) => [p.id, p]));
  const collapsed = localStorage.getItem('ercs.sidebarCollapsed') === '1';
  root.innerHTML = `<div class="app ${collapsed ? 'collapsed' : ''}">
    <aside class="sidebar" aria-label="Main navigation">
      <div class="brand"><div class="brand-mark">${icon('siren')}</div>
        <div class="brand-text"><strong>Smart City ERS</strong><span>Islamabad Control</span></div></div>
      <nav class="nav">${NAV.map((g) => `<div class="nav-group"><div class="nav-label">${g.label}</div>
        ${g.items.map((id) => { const p = pagesById[id]; return `<a class="nav-item" href="#/${p.id}" data-page="${p.id}" title="${esc(p.title)}">${icon(p.icon)}<span>${esc(p.navLabel || p.title)}</span>${p.badge ? `<em class="nav-badge" data-badge="${p.id}" hidden></em>` : ''}</a>`; }).join('')}
      </div>`).join('')}</nav>
      <div class="sidebar-footer">
        <div class="sim-note">${icon('info', 'icon-sm')}<span>Academic simulation. Simulated locations, vehicles and hospitals.</span></div>
        <a class="nav-item" href="#" data-logout title="Logout">${icon('log-out')}<span>Logout</span></a>
      </div>
    </aside>
    <div class="sidebar-overlay"></div>
    <div class="main">
      <header class="topbar">
        <button class="icon-button" data-toggle-sidebar aria-label="Toggle sidebar">${icon('menu')}</button>
        <div class="topbar-title"><h1 id="page-title">Dashboard</h1><p id="page-subtitle"></p></div>
        <div class="topbar-actions">
          <form class="global-search" role="search"><span>${icon('search', 'icon-sm')}</span>
            <input class="input" name="q" placeholder="Find emergency, e.g. EM-1005" aria-label="Search emergencies"></form>
          <div class="clock" id="clock"></div>
          <button class="icon-button" data-notifications aria-label="Notifications">${icon('bell')}<span class="count" hidden></span></button>
          <div class="profile-chip" data-profile tabindex="0"><div class="avatar">${esc(initials(store.me.fullName))}</div>
            <div class="who"><strong data-me-name>${esc(store.me.fullName)}</strong><span>Administrator</span></div>${icon('chevron-down', 'icon-sm')}</div>
        </div>
      </header>
      <main class="content" id="page" tabindex="-1"></main>
    </div>
  </div>`;

  const app = $('.app');
  $('[data-toggle-sidebar]').onclick = () => {
    if (window.matchMedia('(max-width: 900px)').matches) app.classList.toggle('mobile-open');
    else {
      app.classList.toggle('collapsed');
      localStorage.setItem('ercs.sidebarCollapsed', app.classList.contains('collapsed') ? '1' : '0');
    }
  };
  $('.sidebar-overlay').onclick = () => app.classList.remove('mobile-open');
  $('[data-logout]').onclick = (e) => { e.preventDefault(); logout(); };
  $('.nav').addEventListener('click', (e) => { if (e.target.closest('.nav-item')) app.classList.remove('mobile-open'); });

  $('.global-search').addEventListener('submit', async (e) => {
    e.preventDefault();
    const q = e.target.q.value.trim();
    if (!q) return;
    const m = q.toUpperCase().replace(/\s+/g, '').match(/^(?:EM-?)?(\d{3,9})$/);
    if (m) { openEmergencyDetail(Number(m[1])); e.target.q.value = ''; }
    else { location.hash = `#/emergencies?q=${encodeURIComponent(q)}`; }
  });

  $('[data-profile]').onclick = (e) => {
    const m = openMenu(e.currentTarget, `<div class="menu-head"><div class="strong">${esc(store.me.fullName)}</div>
      <div class="tiny muted">@${esc(store.me.username)} · ${esc(store.me.email)}</div></div>
      <button class="menu-item" data-go="settings">${icon('settings', 'icon-sm')}Settings & profile</button>
      <button class="menu-item" data-go="admins">${icon('users', 'icon-sm')}Admin management</button>
      <button class="menu-item danger" data-out>${icon('log-out', 'icon-sm')}Logout</button>`);
    m.querySelectorAll('[data-go]').forEach((b) => { b.onclick = () => { closeMenus(); location.hash = `#/${b.dataset.go}`; }; });
    m.querySelector('[data-out]').onclick = () => { closeMenus(); logout(); };
  };

  $('[data-notifications]').onclick = (e) => {
    const items = alerts.length ? alerts.map((a) => `<div class="notif-item" data-id="${a.id}">
        <span class="pulse-dot" style="margin-top:6px"></span><div class="grow" style="min-width:0">
        <div class="row" style="gap:8px"><span class="strong">${esc(a.code)}</span>${severityBadge(a.severity)}</div>
        <div class="small muted ellipsis">${esc(a.type)} · ${esc(a.locationName)} · ${timeAgo(a.createdAt)}</div></div></div>`).join('')
      : '<div class="empty-state" style="padding:24px">No urgent pending emergencies.</div>';
    const m = openMenu(e.currentTarget, `<div class="menu-head row-between"><span class="strong">Critical & high alerts</span>
      <span class="tiny muted">awaiting dispatch</span></div><div class="notif-list">${items}</div>
      <div style="padding:6px"><button class="menu-item" data-go-dispatch>${icon('navigation', 'icon-sm')}Open Dispatch Center</button></div>`);
    m.querySelectorAll('.notif-item').forEach((n) => { n.onclick = () => { closeMenus(); openEmergencyDetail(Number(n.dataset.id)); }; });
    m.querySelector('[data-go-dispatch]').onclick = () => { closeMenus(); location.hash = '#/dispatch'; };
  };

  const tick = () => {
    const now = new Date();
    const c = $('#clock');
    if (c) c.innerHTML = `${now.toLocaleTimeString(undefined, { hour: '2-digit', minute: '2-digit', second: '2-digit' })}<span>${now.toLocaleDateString(undefined, { weekday: 'short', day: '2-digit', month: 'short', year: 'numeric' })}</span>`;
  };
  tick();
  clockTimer = setInterval(tick, 1000);
}

// ---------------------------------------------------------------- router
function parseHash() {
  const raw = location.hash.replace(/^#\/?/, '') || 'dashboard';
  const [path, query = ''] = raw.split('?');
  const params = Object.fromEntries(new URLSearchParams(query));
  return { id: path || 'dashboard', params };
}

async function route() {
  if (!store.me) return;
  const { id, params } = parseHash();
  const page = PAGES.find((p) => p.id === id) || dashboard;
  if (currentCleanup) { try { currentCleanup(); } catch { /* ignore */ } currentCleanup = null; }
  closeMenus();
  document.querySelectorAll('.nav-item[data-page]').forEach((a) => a.classList.toggle('active', a.dataset.page === page.id));
  document.getElementById('page-title').textContent = page.title;
  document.getElementById('page-subtitle').textContent = page.subtitle || '';
  document.title = `${page.title} · Smart City ERS`;
  const el = document.getElementById('page');
  el.innerHTML = '';
  el.className = 'content page-enter';
  void el.offsetWidth;
  try {
    currentCleanup = (await page.render(el, params)) || null;
  } catch (err) {
    el.innerHTML = `<div class="card">${err && err.status === 401 ? '' : `<div class="empty-state error-state"><div class="e-icon">${icon('triangle-alert', 'icon-lg')}</div><h4>Could not open this page</h4><p>${esc(err.message || err)}</p></div>`}</div>`;
  }
  el.focus({ preventScroll: true });
  window.scrollTo(0, 0);
}
window.addEventListener('hashchange', route);

// ---------------------------------------------------------------- polling
// Badges and alerts refresh every 20 s, but only while the operator is
// active: an idle console is allowed to reach the session idle timeout.
['mousemove', 'keydown', 'click', 'touchstart'].forEach((ev) =>
  window.addEventListener(ev, () => { lastActivity = Date.now(); }, { passive: true }));

async function refreshBadges() {
  if (!store.me) return;
  try {
    const [stats, recent] = await Promise.all([api.get('/api/dashboard/stats'), api.get('/api/dashboard/recent')]);
    alerts = recent.criticalAlerts || [];
    const set = (id, n) => {
      const b = document.querySelector(`[data-badge="${id}"]`);
      if (b) { b.hidden = !n; b.textContent = n; }
    };
    set('emergencies', stats.pendingEmergencies);
    set('dispatch', stats.pendingEmergencies);
    const c = document.querySelector('[data-notifications] .count');
    if (c) { c.hidden = !alerts.length; c.textContent = alerts.length; }
  } catch { /* handled by 401 handler */ }
}

function startPolling() {
  clearInterval(pollTimer);
  refreshBadges();
  pollTimer = setInterval(() => {
    if (document.hidden) return;
    if (Date.now() - lastActivity > 25 * 60 * 1000) return;
    refreshBadges();
  }, 20000);
}
onDataChanged(() => refreshBadges());

boot();
export { h };
