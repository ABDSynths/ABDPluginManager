import { invokeBridge, subscribeBridgeEvents } from './bridge.js';
import { t } from './i18n.js';
import { renderProductCards } from './render_cards.js';
import { openSettingsModal, saveSettingsFromModal } from './settings_modal.js';

const $ = (s) => document.querySelector(s);

const state = {
  locale: 'es',
  filter: 'all',
  query: '',
  config: {},
  catalog: { online: false, sourceUrl: '', manager: {}, products: [] },
  selections: new Map(),
  progress: new Map(),
};

function showToast(msg) {
  const el = $('#pm-toast');
  el.textContent = msg;
  el.hidden = false;
  clearTimeout(showToast._timer);
  showToast._timer = setTimeout(() => { el.hidden = true; }, 3500);
}

function matchesFilter(p) {
  if (state.filter === 'installed' && !p.installed) return false;
  if (state.filter === 'updates' && !p.updateAvailable) return false;
  if (state.filter === 'synth' && (p.archetype || 'dedicated_synth') !== 'dedicated_synth') return false;
  if (state.filter === 'host' && !['workstation_host', 'modular_lab'].includes(p.archetype)) return false;
  if (state.filter === 'tool' && ['dedicated_synth', 'workstation_host', 'modular_lab'].includes(p.archetype || 'dedicated_synth')) return false;
  const q = state.query.trim().toLowerCase();
  if (!q) return true;
  return `${p.appName || ''} ${p.product || ''} ${p.tagline || ''} ${p.taglineEs || ''}`.toLowerCase().includes(q);
}

function renderAll() {
  const net = $('#pm-net-badge');
  net.textContent = state.catalog.online ? t(state.locale, 'online') : t(state.locale, 'offline');
  net.className = `pm-pill ${state.catalog.online ? 'pm-pill--ok' : 'pm-pill--warn'}`;
  $('#pm-source-url').textContent = state.catalog.sourceUrl || 'ajabadia.es';
  $('#pm-channel').value = state.config.channel || 'prod';
  $('#btn-locale').textContent = state.locale === 'es' ? 'EN' : 'ES';
  $('#btn-refresh').textContent = t(state.locale, 'refresh');
  $('#btn-settings').textContent = t(state.locale, 'settings');
  $('#pm-search').placeholder = t(state.locale, 'searchPlaceholder');

  const updatesCount = (state.catalog.products || []).filter((p) => p.updateAvailable).length;
  const updBtn = $('#btn-update-all');
  updBtn.hidden = updatesCount === 0;
  updBtn.textContent = `${t(state.locale, 'updateAll')} (${updatesCount})`;

  document.querySelectorAll('#pm-tabs .pm-tab').forEach((tab) => {
    tab.textContent = t(state.locale, `tabs.${tab.dataset.filter}`);
    tab.classList.toggle('is-active', tab.dataset.filter === state.filter);
  });

  const filtered = (state.catalog.products || []).filter(matchesFilter);
  renderProductCards($('#pm-grid'), filtered, state, {
    onToggleFormat(pid, fmt) {
      const set = state.selections.get(pid) || new Set();
      if (set.has(fmt)) set.delete(fmt);
      else set.add(fmt);
      state.selections.set(pid, set);
      renderAll();
    },
    async onInstallOrApply(pid) {
      const prod = (state.catalog.products || []).find((x) => x.product === pid);
      const sel = Array.from(state.selections.get(pid) || []);
      const inst = Object.keys(prod?.installedFormatPaths || {});
      const removeFormats = inst.filter((f) => !sel.includes(f));
      await invokeBridge('installProduct', { productId: pid, formats: sel, removeFormats });
    },
    async onUninstall(pid) {
      const prod = (state.catalog.products || []).find((x) => x.product === pid);
      const inst = Object.keys(prod?.installedFormatPaths || {});
      await invokeBridge('uninstallProduct', { productId: pid, appName: prod?.appName || pid, formats: inst });
    },
  });
}

function applyPayload(data) {
  if (data?.config) {
    state.config = data.config;
    if (data.config.locale) state.locale = data.config.locale;
  }
  if (data?.catalog) state.catalog = data.catalog;
  renderAll();
}

async function init() {
  subscribeBridgeEvents((evt) => {
    if (evt?.type === 'state') {
      state.progress.clear();
      applyPayload(evt.data);
    } else if (evt?.type === 'progress') {
      state.progress.set(evt.data.productId, evt.data);
      renderAll();
    } else if (evt?.type === 'toast' && evt.data?.message) {
      showToast(evt.data.message);
    }
  });

  $('#pm-tabs').querySelectorAll('.pm-tab').forEach((tab) => {
    tab.onclick = () => { state.filter = tab.dataset.filter; renderAll(); };
  });
  $('#pm-search').oninput = (e) => { state.query = e.target.value; renderAll(); };
  $('#pm-channel').onchange = async (e) => {
    await invokeBridge('saveSettings', { ...state.config, channel: e.target.value, locale: state.locale });
  };
  $('#btn-locale').onclick = async () => {
    state.locale = state.locale === 'es' ? 'en' : 'es';
    await invokeBridge('saveSettings', { ...state.config, locale: state.locale });
    renderAll();
  };
  $('#btn-refresh').onclick = () => invokeBridge('refreshCatalog');
  $('#btn-update-all').onclick = () => invokeBridge('updateAll');
  $('#btn-settings').onclick = () => openSettingsModal($('#pm-settings-modal'), $('#pm-settings-body'), state.config, state.locale);
  $('#btn-close-settings').onclick = () => $('#pm-settings-modal').close();
  $('#btn-save-settings').onclick = () => saveSettingsFromModal($('#pm-settings-modal'), $('#pm-settings-body'), state);

  applyPayload(await invokeBridge('getState'));
  invokeBridge('refreshCatalog');
}

init();
