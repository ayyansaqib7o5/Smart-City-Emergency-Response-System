// =============================================================================
//  Authentication screens: Login and Initial Admin Setup.
//  There is no public registration: the setup page only appears while the
//  backend reports that zero administrator accounts exist.
// =============================================================================
import { api, setCsrfToken } from './api.js';
import { icon } from './icons.js';
import { esc, showErrors, clearErrors, formData, withBusy, toast } from './components.js';

const REMEMBER_KEY = 'ercs.rememberedUsername';  // username only - never passwords or tokens

function heroHtml() {
  return `<section class="auth-hero">
    <div class="auth-hero-inner">
      <div class="row" style="gap:14px">
        <div class="brand-mark" style="width:46px;height:46px;border-radius:13px">${icon('siren', 'icon-lg')}</div>
        <div class="brand-text"><strong style="font-size:17px">Smart City ERS</strong><span>Islamabad Control Room</span></div>
      </div>
      <div class="auth-hero-copy">
        <span class="eyebrow">${icon('radio', 'icon-sm')} Emergency Operations Console</span>
        <h1>Coordinate every response from one command center.</h1>
        <p>Register incidents, triage them by severity, dispatch the nearest suitable unit and track every case to completion across a simulated city road network.</p>
      </div>
      <ul class="feature-list">
        <li>${icon('list-ordered')}<div><b>Priority triage</b><span>Binary-heap priority queue orders cases by severity and wait time.</span></div></li>
        <li>${icon('route')}<div><b>Shortest-route dispatch</b><span>Dijkstra over a weighted road graph recommends the nearest unit.</span></div></li>
        <li>${icon('shield-check')}<div><b>Secure admin access</b><span>Salted PBKDF2 password hashing, HttpOnly sessions, CSRF protection.</span></div></li>
      </ul>
      <p class="auth-disclaimer">${icon('info', 'icon-sm')} Academic simulation for the Data Structures Lab. Not connected to any real emergency service, GPS or hospital system.</p>
    </div>
  </section>`;
}

function passwordField(name, label, autocomplete) {
  return `<div class="field" data-field="${name}">
    <label for="${name}">${label}<span class="req">*</span></label>
    <div class="input-wrap">
      <input class="input" id="${name}" name="${name}" type="password" autocomplete="${autocomplete}" required>
      <button type="button" class="trail" data-toggle="${name}" aria-label="Show password">${icon('eye', 'icon-sm')}</button>
    </div></div>`;
}

function wirePasswordToggles(root) {
  root.querySelectorAll('[data-toggle]').forEach((btn) => {
    btn.onclick = () => {
      const input = root.querySelector(`#${btn.dataset.toggle}`);
      const show = input.type === 'password';
      input.type = show ? 'text' : 'password';
      btn.innerHTML = icon(show ? 'eye-off' : 'eye', 'icon-sm');
      btn.setAttribute('aria-label', show ? 'Hide password' : 'Show password');
    };
  });
}

export function renderLogin(root, { onSuccess, notice = '' }) {
  const remembered = localStorage.getItem(REMEMBER_KEY) || '';
  root.innerHTML = `<div class="auth-shell">${heroHtml()}
    <section class="auth-panel">
      <form class="auth-card" novalidate>
        <div class="auth-card-head">
          <div class="auth-icon">${icon('lock', 'icon-lg')}</div>
          <h2>Administrator sign in</h2>
          <p>Authorised control-room staff only.</p>
        </div>
        ${notice ? `<div class="form-alert warn mb-2">${icon('clock', 'icon-sm')}<div>${esc(notice)}</div></div>` : ''}
        <div class="stack" style="gap:14px">
          <div class="field" data-field="identifier">
            <label for="identifier">Username or email<span class="req">*</span></label>
            <div class="input-wrap"><span class="lead">${icon('user', 'icon-sm')}</span>
              <input class="input with-icon" id="identifier" name="identifier" autocomplete="username" value="${esc(remembered)}" required></div>
          </div>
          ${passwordField('password', 'Password', 'current-password')}
          <div class="row-between">
            <label class="checkbox"><input type="checkbox" name="remember" ${remembered ? 'checked' : ''}> Remember username</label>
            <span class="tiny faint">Session expires after 30 min idle</span>
          </div>
          <button class="btn btn-primary btn-block" type="submit" data-busy="Signing in..." style="height:42px">${icon('log-out', 'icon-sm')}Sign in</button>
        </div>
        <p class="auth-foot">No public registration. New administrators are created by an existing administrator.</p>
      </form>
    </section></div>`;
  const form = root.querySelector('form');
  wirePasswordToggles(form);
  setTimeout(() => (remembered ? form.password : form.identifier).focus(), 50);
  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    clearErrors(form);
    const data = formData(form);
    const fields = {};
    if (!data.identifier.trim()) fields.identifier = 'Enter your username or email.';
    if (!data.password) fields.password = 'Enter your password.';
    if (Object.keys(fields).length) { showErrors(form, { code: 'VALIDATION_ERROR', message: '', fields }); return; }
    const btn = form.querySelector('button[type=submit]');
    await withBusy(btn, async () => {
      try {
        const res = await api.post('/api/auth/login', { identifier: data.identifier.trim(), password: data.password }, { silent401: true });
        if (data.remember) localStorage.setItem(REMEMBER_KEY, data.identifier.trim());
        else localStorage.removeItem(REMEMBER_KEY);
        setCsrfToken(res.csrfToken);
        onSuccess(res);
      } catch (err) {
        showErrors(form, err);
        form.password.value = '';
      }
    });
  });
}

function strength(pw) {
  let s = 0;
  if (pw.length >= 8) s++;
  if (pw.length >= 12) s++;
  if (/[a-z]/.test(pw) && /[A-Z]/.test(pw)) s++;
  if (/\d/.test(pw)) s++;
  if (/[^A-Za-z0-9]/.test(pw)) s++;
  return Math.min(4, s);
}

export function renderSetup(root, { onDone }) {
  root.innerHTML = `<div class="auth-shell">${heroHtml()}
    <section class="auth-panel">
      <form class="auth-card wide" novalidate>
        <div class="auth-card-head">
          <div class="auth-icon green">${icon('shield-check', 'icon-lg')}</div>
          <h2>Initial administrator setup</h2>
          <p>No administrator exists yet. Create the first account to secure this console. This page disappears once setup is complete.</p>
        </div>
        <div class="form-grid">
          <div class="field full" data-field="fullName"><label for="fullName">Full name<span class="req">*</span></label>
            <input class="input" id="fullName" name="fullName" autocomplete="name" placeholder="e.g. Muhammad Ayyan"></div>
          <div class="field" data-field="username"><label for="username">Username<span class="req">*</span></label>
            <input class="input" id="username" name="username" autocomplete="username" placeholder="e.g. ayyan"></div>
          <div class="field" data-field="email"><label for="email">Email<span class="req">*</span></label>
            <input class="input" id="email" name="email" type="email" autocomplete="email" placeholder="name@example.com"></div>
          ${passwordField('password', 'Password', 'new-password')}
          ${passwordField('confirmPassword', 'Confirm password', 'new-password')}
          <div class="full">
            <div class="strength"><span></span><span></span><span></span><span></span></div>
            <div class="hint tiny faint mt-1">At least 8 characters with upper-case, lower-case letters and a number.</div>
          </div>
        </div>
        <button class="btn btn-primary btn-block mt-3" type="submit" data-busy="Creating account..." style="height:42px">${icon('user-plus', 'icon-sm')}Create administrator</button>
      </form>
    </section></div>`;
  const form = root.querySelector('form');
  wirePasswordToggles(form);
  const bars = [...form.querySelectorAll('.strength span')];
  form.password.addEventListener('input', () => {
    const s = strength(form.password.value);
    bars.forEach((b, i) => { b.className = i < s ? `on s${s}` : ''; });
  });
  setTimeout(() => form.fullName.focus(), 50);
  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    clearErrors(form);
    const data = formData(form);
    const fields = {};
    ['fullName', 'username', 'email', 'password', 'confirmPassword'].forEach((k) => { if (!data[k].trim()) fields[k] = 'This field is required.'; });
    if (data.password && data.confirmPassword && data.password !== data.confirmPassword) fields.confirmPassword = 'Passwords do not match.';
    if (Object.keys(fields).length) { showErrors(form, { code: 'VALIDATION_ERROR', message: '', fields }); return; }
    await withBusy(form.querySelector('button[type=submit]'), async () => {
      try {
        await api.post('/api/auth/setup', data);
        localStorage.setItem(REMEMBER_KEY, data.username.trim());
        toast('success', 'Administrator created', 'Sign in with your new account.');
        onDone();
      } catch (err) {
        showErrors(form, err);
      }
    });
  });
}
