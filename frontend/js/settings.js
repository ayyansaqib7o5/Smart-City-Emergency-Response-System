// Settings - profile, password, session, simulation parameters, storage, undo history and project information.
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtDateTime, timeAgo, fmtBytes, initials, loadingHtml, errorHtml, field, formData, showErrors, clearErrors,
  withBusy, toast, requireFields,
} from './components.js';
import { store, dataChanged } from './store.js';
import { undoLast } from './undo.js';

async function render(el) {
  el.innerHTML = loadingHtml();
  let s; let info;
  try {
    [s, info] = await Promise.all([api.get('/api/settings'), api.get('/api/system/info')]);
  } catch (err) { el.innerHTML = errorHtml(err); return undefined; }
  const p = s.profile;
  el.innerHTML = `<div class="page-head"><div><h2>Settings</h2><p>Your profile, security, simulation parameters and system information.</p></div></div>
    <div class="grid grid-2">
      <div class="col-stack">
        <div class="card pad"><h3 class="card-title">${icon('user', 'icon-sm')} Profile</h3>
          <div class="profile-row"><span class="avatar lg">${esc(initials(p.fullName))}</span><div><b>${esc(p.fullName)}</b><div class="small muted">@${esc(p.username)} · administrator since ${fmtDateTime(p.createdAt)}</div></div></div>
          <form id="profile" novalidate><div class="form-grid">
            ${field({ name: 'fullName', label: 'Full name', required: true, value: p.fullName })}
            ${field({ name: 'email', label: 'Email', required: true, type: 'email', value: p.email })}
          </div><div class="row mt-2"><button class="btn btn-primary btn-sm" data-busy="Saving...">${icon('check', 'icon-sm')}Save profile</button></div></form></div>
        <div class="card pad"><h3 class="card-title">${icon('key-round', 'icon-sm')} Change password</h3>
          <form id="pw" novalidate autocomplete="off">
            ${field({ name: 'currentPassword', label: 'Current password', required: true, type: 'password', attrs: 'autocomplete="current-password"' })}
            <div class="form-grid">
              ${field({ name: 'newPassword', label: 'New password', required: true, type: 'password', hint: '8+ characters with upper-case, lower-case and a digit.', attrs: 'autocomplete="new-password"' })}
              ${field({ name: 'confirmPassword', label: 'Confirm new password', required: true, type: 'password', attrs: 'autocomplete="new-password"' })}
            </div>
            <div class="row mt-2"><button class="btn btn-primary btn-sm" data-busy="Updating...">${icon('lock', 'icon-sm')}Update password</button></div>
            <p class="tiny faint mt-2">Changing your password signs out your other sessions.</p></form></div>
        <div class="card pad"><h3 class="card-title">${icon('gauge', 'icon-sm')} Simulation parameters</h3>
          <p class="small muted">${esc(s.simulation.note)} Allowed range 10-120 km/h.</p>
          <form id="sim" novalidate><div class="form-grid three">
            ${Object.entries(s.simulation.speeds).map(([t, v]) => field({ name: t, label: `${t} (km/h)`, type: 'number', value: v, attrs: 'min="10" max="120" step="1"' })).join('')}
          </div><div class="row mt-2"><button class="btn btn-primary btn-sm" data-busy="Saving...">${icon('check', 'icon-sm')}Save speeds</button></div></form></div>
      </div>
      <div class="col-stack">
        <div class="card pad"><h3 class="card-title">${icon('shield-check', 'icon-sm')} Session &amp; security</h3>
          <div class="kv-list">
            <div><span>Signed in</span><b>${fmtDateTime(s.session.createdAt)}</b></div>
            <div><span>Idle timeout</span><b>${s.security.sessionIdleMinutes} minutes of inactivity</b></div>
            <div><span>Session expires at the latest</span><b>${fmtDateTime(s.session.absoluteExpiresAt)}</b></div>
            <div><span>Password hashing</span><b>${esc(s.security.passwordHashing)}</b></div>
            <div><span>Hash iterations</span><b>${Number(s.security.iterations).toLocaleString()}</b></div>
            <div><span>Session cookie</span><b>HttpOnly, SameSite=Strict, random 256-bit token</b></div>
            <div><span>CSRF protection</span><b>Per-session token header + Origin check</b></div>
          </div></div>
        <div class="card pad"><h3 class="card-title">${icon('undo-2', 'icon-sm')} Undo history</h3>
          <p class="small muted">Reversible actions (create / delete of emergencies, vehicles and hospitals) are pushed on a stack. Undo pops the most recent one.</p>
          <div id="undo">${loadingHtml()}</div></div>
        <div class="card pad"><h3 class="card-title">${icon('database', 'icon-sm')} Data storage</h3>
          <p class="small muted">JSON files written atomically (temporary file, then replace). Folder: <code>${esc(s.storage.dataDirectory)}</code></p>
          <div class="table-wrap"><table class="data-table compact"><thead><tr><th>File</th><th class="right">Size</th><th>Modified</th></tr></thead><tbody>
            ${s.storage.files.map((f) => `<tr><td><code>${esc(f.name)}</code></td><td class="right">${fmtBytes(f.bytes)}</td><td class="small">${f.modified ? fmtDateTime(f.modified) : '-'}</td></tr>`).join('')}
          </tbody></table></div><div class="tiny faint mt-1">Total ${fmtBytes(s.storage.totalBytes)}</div></div>
        <div class="card pad about-card"><h3 class="card-title">${icon('info', 'icon-sm')} About</h3>
          <div class="kv-list">
            <div><span>Application</span><b>${esc(info.application)} v${esc(info.version)}</b></div>
            <div><span>Course</span><b>${esc(info.course)}</b></div>
            <div><span>Instructor</span><b>${esc(info.instructor)}</b></div>
            <div><span>Server running since</span><b>${fmtDateTime(info.startedAt)}</b></div>
          </div>
          <div class="section-title">Team</div>
          <div class="team-list">${info.team.map((m) => `<div><span class="avatar sm">${esc(initials(m.replace(/\(.*\)/, '')))}</span>${esc(m)}</div>`).join('')}</div>
          <div class="form-alert warn mt-2">${icon('triangle-alert', 'icon-sm')}<div>${esc(info.disclaimer)}</div></div></div>
      </div>
    </div>`;

  const loadUndo = async () => {
    const box = el.querySelector('#undo');
    try {
      const r = await api.get('/api/undo');
      box.innerHTML = r.items.length ? `<div class="undo-list">${r.items.map((u, i) => `<div class="undo-row ${i === 0 ? 'top' : ''}"><span>${esc(u.description)}</span><span class="tiny faint">${esc(u.actor)} · ${timeAgo(u.timestamp)}</span></div>`).join('')}</div>
        <div class="row mt-2"><button class="btn btn-outline btn-sm" data-undo>${icon('undo-2', 'icon-sm')}Undo "${esc(r.items[0].description)}"</button><span class="tiny faint">${r.size} action(s) on the stack</span></div>`
        : '<p class="small muted">Nothing to undo.</p>';
      const b = box.querySelector('[data-undo]');
      if (b) b.onclick = () => undoLast(loadUndo);
    } catch (err) { box.innerHTML = errorHtml(err); }
  };

  const profile = el.querySelector('#profile');
  profile.addEventListener('submit', async (ev) => {
    ev.preventDefault();
    clearErrors(profile);
    const missing = requireFields(profile, ['fullName', 'email'], { fullName: 'Full name', email: 'Email' });
    if (missing) return showErrors(profile, missing);
    await withBusy(profile.querySelector('button'), async () => {
      try {
        const r = await api.put(`/api/admins/${p.id}`, formData(profile));
        store.me = { ...store.me, ...r.admin };
        toast('success', 'Profile saved', 'Your details were updated.');
        dataChanged();
        document.querySelectorAll('[data-me-name]').forEach((n) => { n.textContent = r.admin.fullName; });
      } catch (err) { showErrors(profile, err); }
    });
  });
  const pw = el.querySelector('#pw');
  pw.addEventListener('submit', async (ev) => {
    ev.preventDefault();
    clearErrors(pw);
    const missing = requireFields(pw, ['currentPassword', 'newPassword', 'confirmPassword'], { currentPassword: 'Current password', newPassword: 'New password', confirmPassword: 'Confirmation' });
    if (missing) return showErrors(pw, missing);
    await withBusy(pw.querySelector('button'), async () => {
      try {
        const r = await api.post('/api/auth/change-password', formData(pw));
        pw.reset();
        toast('success', 'Password changed', r.message);
      } catch (err) { showErrors(pw, err); }
    });
  });
  const sim = el.querySelector('#sim');
  sim.addEventListener('submit', async (ev) => {
    ev.preventDefault();
    clearErrors(sim);
    const d = formData(sim);
    const speeds = {};
    Object.keys(d).forEach((k) => { speeds[k] = Number(d[k]); });
    await withBusy(sim.querySelector('button'), async () => {
      try {
        await api.put('/api/settings/simulation', { speeds });
        toast('success', 'Simulation updated', 'New ETA estimates use these speeds.');
      } catch (err) {
        if (err.fields && err.fields.speeds) err.fields = { [Object.keys(speeds)[0]]: err.fields.speeds };
        showErrors(sim, err);
      }
    });
  });
  await loadUndo();
  return undefined;
}

export default { id: 'settings', title: 'Settings', subtitle: 'Profile, security and system settings', icon: 'settings', render };
