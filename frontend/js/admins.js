// Admin Management - administrators can create other administrators (no public registration).
import { api } from './api.js';
import { icon } from './icons.js';
import {
  esc, fmtDateTime, timeAgo, statusBadge, initials, loadingHtml, errorHtml, emptyHtml, openModal, confirmDialog,
  field, formData, showErrors, clearErrors, withBusy, toast, toastError, requireFields,
} from './components.js';
import { store } from './store.js';

async function render(el) {
  el.innerHTML = `<div class="page-head"><div><h2>Admin management</h2>
      <p>Only signed-in administrators can create accounts. Passwords are hashed with PBKDF2-HMAC-SHA256 and a random salt; they are never stored or shown in plain text.</p></div>
      <div class="actions"><button class="btn btn-primary" data-new>${icon('user-plus', 'icon-sm')}Add Administrator</button></div></div>
    <div class="grid grid-3-1">
      <div class="card"><div class="card-head"><h3>${icon('users', 'icon-sm')} Administrators</h3><span class="small muted" id="count"></span></div><div id="list">${loadingHtml()}</div></div>
      <div class="card"><div class="card-head"><h3>${icon('history', 'icon-sm')} Audit log</h3><span class="small muted">stack · most recent first</span></div><div id="audit" class="card-body">${loadingHtml()}</div></div>
    </div>`;
  const listEl = el.querySelector('#list');

  const load = async () => {
    try {
      const res = await api.get('/api/admins');
      el.querySelector('#count').textContent = `${res.items.length} total · ${res.activeCount} active`;
      if (!res.items.length) { listEl.innerHTML = emptyHtml('No administrators', '', 'users'); return; }
      listEl.innerHTML = `<div class="table-wrap"><table class="data-table"><thead><tr><th>Administrator</th><th>Username</th><th>Status</th><th>Last login</th><th>Created</th><th>Sessions</th><th></th></tr></thead><tbody>
        ${res.items.map((a) => {
          const self = store.me && store.me.id === a.id;
          return `<tr data-id="${a.id}" class="clickable">
          <td><div class="cell-flex"><span class="avatar sm">${esc(initials(a.fullName))}</span><div><div class="cell-main">${esc(a.fullName)} ${self ? '<span class="badge badge-blue">You</span>' : ''}</div><div class="cell-sub">${esc(a.email)}</div></div></div></td>
          <td><code>${esc(a.username)}</code></td>
          <td>${statusBadge(a.active ? 'Active' : 'Inactive')}</td>
          <td class="small">${a.lastLoginAt ? `${fmtDateTime(a.lastLoginAt)}<div class="cell-sub">${timeAgo(a.lastLoginAt)}</div>` : '<span class="faint">Never</span>'}</td>
          <td class="small">${fmtDateTime(a.createdAt)}<div class="cell-sub">by ${esc(a.createdBy || 'initial setup')}</div></td>
          <td>${a.activeSessions}</td>
          <td class="actions"><div class="action-group">
            <button class="action-btn" title="Edit" data-act="edit" data-id="${a.id}">${icon('pencil', 'icon-sm')}</button>
            ${self ? '' : `<button class="action-btn" title="${a.active ? 'Deactivate' : 'Activate'}" data-act="toggle" data-id="${a.id}" data-active="${a.active ? 1 : 0}" data-name="${esc(a.username)}">${icon(a.active ? 'ban' : 'circle-check', 'icon-sm')}</button>
            <button class="action-btn danger" title="Delete" data-act="delete" data-id="${a.id}" data-name="${esc(a.username)}">${icon('trash-2', 'icon-sm')}</button>`}
          </div></td></tr>`;
        }).join('')}</tbody></table></div>`;
    } catch (err) { listEl.innerHTML = errorHtml(err); }
  };

  const loadAudit = async () => {
    const box = el.querySelector('#audit');
    try {
      const res = await api.get('/api/audit', { limit: 40 });
      box.innerHTML = res.items.length ? `<ul class="timeline compact">${res.items.map((a) => `<li><div class="small" style="color:var(--text-2)">${esc(a.summary)}</div><div class="t">${esc(a.actor)} · ${timeAgo(a.timestamp)} · <code>${esc(a.action)}</code></div></li>`).join('')}</ul>
        <div class="tiny faint mt-2">Showing ${res.items.length} of ${res.total} entries.</div>` : emptyHtml('No activity yet', 'Actions by administrators are recorded here.', 'history');
    } catch (err) { box.innerHTML = errorHtml(err); }
  };

  listEl.addEventListener('click', async (ev) => {
    const b = ev.target.closest('[data-act]');
    const row = ev.target.closest('tr[data-id]');
    if (!row) return;
    const id = Number(row.dataset.id);
    if (!b) return openAdminDetail(id);
    const refresh = () => { load(); loadAudit(); };
    if (b.dataset.act === 'edit') {
      try { const { admin } = await api.get(`/api/admins/${id}`); openAdminForm(admin, refresh); } catch (err) { toastError(err); }
    }
    if (b.dataset.act === 'toggle') {
      const activate = b.dataset.active !== '1';
      const ok = await confirmDialog({
        title: `${activate ? 'Activate' : 'Deactivate'} ${esc(b.dataset.name)}?`,
        message: activate ? 'The administrator will be able to sign in again.' : 'The administrator will be signed out immediately and cannot sign in until reactivated.',
        confirmLabel: activate ? 'Activate' : 'Deactivate', danger: !activate,
      });
      if (!ok) return;
      try { await api.put(`/api/admins/${id}`, { active: activate }); toast('success', activate ? 'Administrator activated' : 'Administrator deactivated', b.dataset.name); refresh(); } catch (err) { toastError(err); }
    }
    if (b.dataset.act === 'delete') {
      const ok = await confirmDialog({ title: `Delete ${esc(b.dataset.name)}?`, message: 'The account is permanently removed and its sessions are ended. This cannot be undone.', confirmLabel: 'Delete administrator' });
      if (!ok) return;
      try { const r = await api.del(`/api/admins/${id}`); toast('success', 'Administrator removed', r.message); refresh(); } catch (err) { toastError(err); }
    }
  });
  el.querySelector('[data-new]').onclick = () => openAdminForm(null, () => { load(); loadAudit(); });
  await Promise.all([load(), loadAudit()]);
}

function openAdminForm(existing, onSaved) {
  const isEdit = !!existing;
  const a = existing || {};
  const body = document.createElement('form');
  body.noValidate = true;
  body.autocomplete = 'off';
  body.innerHTML = `<div class="form-grid">
      ${field({ name: 'fullName', label: 'Full name', required: true, value: a.fullName || '' })}
      ${field({ name: 'email', label: 'Email', required: true, type: 'email', value: a.email || '' })}
      ${isEdit ? `<div class="field"><label>Username</label><input class="input" value="${esc(a.username)}" disabled><div class="hint">Usernames cannot be changed.</div></div>` : field({ name: 'username', label: 'Username', required: true, hint: '3-32 characters: letters, digits, dot, dash or underscore.', attrs: 'autocomplete="off"' })}
      ${isEdit ? '' : `${field({ name: 'password', label: 'Password', required: true, type: 'password', hint: 'At least 8 characters with upper-case, lower-case and a digit.', attrs: 'autocomplete="new-password"' })}
      ${field({ name: 'confirmPassword', label: 'Confirm password', required: true, type: 'password', attrs: 'autocomplete="new-password"' })}`}
    </div>`;
  const m = openModal({
    title: isEdit ? `Edit ${a.username}` : 'Add administrator', subtitle: isEdit ? '' : 'The new administrator can sign in immediately with these credentials.', body, size: 'lg',
    footer: `<button class="btn btn-outline" data-close>Cancel</button><button class="btn btn-primary" data-save data-busy="Saving...">${icon('check', 'icon-sm')}${isEdit ? 'Save changes' : 'Create administrator'}</button>`,
  });
  const save = async () => {
    clearErrors(body);
    const req = isEdit ? ['fullName', 'email'] : ['fullName', 'email', 'username', 'password', 'confirmPassword'];
    const missing = requireFields(body, req, { fullName: 'Full name', email: 'Email', username: 'Username', password: 'Password', confirmPassword: 'Confirm password' });
    if (missing) return showErrors(body, missing);
    const d = formData(body);
    await withBusy(m.el.querySelector('[data-save]'), async () => {
      try {
        if (isEdit) await api.put(`/api/admins/${a.id}`, { fullName: d.fullName, email: d.email });
        else await api.post('/api/admins', d);
        m.close();
        toast('success', isEdit ? 'Administrator updated' : 'Administrator created', isEdit ? a.username : d.username);
        onSaved();
      } catch (err) { showErrors(body, err); }
    });
  };
  m.el.querySelector('[data-save]').onclick = save;
  body.addEventListener('submit', (ev) => { ev.preventDefault(); save(); });
}

async function openAdminDetail(id) {
  const m = openModal({ title: 'Administrator', body: loadingHtml(), size: 'lg' });
  try {
    const { admin: a, recentActions } = await api.get(`/api/admins/${id}`);
    m.el.querySelector('.modal-header h3').textContent = a.fullName;
    m.body.innerHTML = `<div class="detail-grid">
        <div class="detail-item"><div class="k">Username</div><div class="v">${esc(a.username)}</div></div>
        <div class="detail-item"><div class="k">Email</div><div class="v">${esc(a.email)}</div></div>
        <div class="detail-item"><div class="k">Status</div><div class="v">${statusBadge(a.active ? 'Active' : 'Inactive')}</div></div>
        <div class="detail-item"><div class="k">Created</div><div class="v">${fmtDateTime(a.createdAt)} by ${esc(a.createdBy || 'initial setup')}</div></div>
        <div class="detail-item"><div class="k">Last login</div><div class="v">${a.lastLoginAt ? fmtDateTime(a.lastLoginAt) : 'Never'}</div></div>
        <div class="detail-item"><div class="k">Password changed</div><div class="v">${a.passwordChangedAt ? fmtDateTime(a.passwordChangedAt) : '-'}</div></div>
        <div class="detail-item"><div class="k">Active sessions</div><div class="v">${a.activeSessions}</div></div>
      </div>
      <div class="section-title">Recent actions</div>
      ${recentActions.length ? `<ul class="timeline">${recentActions.map((x) => `<li><div class="small" style="color:var(--text-2)">${esc(x.summary)}</div><div class="t">${fmtDateTime(x.timestamp)} · <code>${esc(x.action)}</code></div></li>`).join('')}</ul>` : '<p class="muted small">No recorded actions.</p>'}`;
  } catch (err) { m.body.innerHTML = errorHtml(err); }
}

export default { id: 'admins', title: 'Admin Management', navLabel: 'Admin Management', subtitle: 'Administrator accounts and audit log', icon: 'shield-check', render };
