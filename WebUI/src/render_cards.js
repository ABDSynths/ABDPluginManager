import { escHtml } from './bridge.js';
import { t } from './i18n.js';

const ALL_FORMATS = [
  { id: 'clap', label: 'CLAP' },
  { id: 'vst3', label: 'VST3' },
  { id: 'vst2', label: 'VST2' },
  { id: 'au', label: 'AU' },
  { id: 'standalone', label: 'Standalone' },
  { id: 'banks', label: 'Banks' },
];

export function renderProductCards(container, products, state, handlers) {
  if (!products.length) {
    container.innerHTML = `<div class="pm-empty">${escHtml(t(state.locale, 'empty'))}</div>`;
    return;
  }

  const os = state.config?.os || 'windows';
  container.innerHTML = products.map((p) => {
    const pid = p.product || '';
    const name = p.appName || pid;
    const tag = state.locale === 'es' ? (p.taglineEs || p.tagline || '') : (p.tagline || '');
    const inst = Boolean(p.installed);
    const upd = Boolean(p.updateAvailable);
    const instPaths = p.installedFormatPaths || {};
    const instSet = new Set(Object.keys(instPaths));
    const selSet = state.selections.get(pid) || new Set(inst ? instSet : (state.config?.defaultFormats || ['clap', 'vst3', 'standalone']));
    state.selections.set(pid, selSet);

    const cardCls = upd ? 'pm-card pm-card--update' : (inst ? 'pm-card pm-card--installed' : 'pm-card');
    const iconUrl = p.icon || p.image || '';
    const initials = name.replace(/^ABD/i, '').slice(0, 3).toUpperCase() || 'ABD';
    const prog = state.progress.get(pid);

    const statusBadge = upd
      ? `<span class="pm-pill pm-pill--warn">${escHtml(t(state.locale, 'updateBadge'))}: ${escHtml(p.availableVersion)}</span>`
      : (inst
        ? `<span class="pm-pill pm-pill--ok">${escHtml(t(state.locale, 'installedLabel'))} ${escHtml(p.installedVersion || p.availableVersion)}</span>`
        : `<span class="pm-pill pm-pill--neutral">${escHtml(t(state.locale, 'availableLabel'))} ${escHtml(p.availableVersion)}</span>`);

    const formatsHtml = ALL_FORMATS.filter((f) => f.id !== 'au' || os === 'macos').map((f) => {
      const cls = ['pm-fmt'];
      if (selSet.has(f.id)) cls.push('is-selected');
      if (instSet.has(f.id)) cls.push('is-installed');
      return `<button type="button" class="${cls.join(' ')}" data-fmt="${escHtml(f.id)}" data-pid="${escHtml(pid)}">${escHtml(f.label)}</button>`;
    }).join('');

    const primaryLabel = upd
      ? t(state.locale, 'update')
      : (inst ? t(state.locale, 'apply') : t(state.locale, 'install'));

    return `<article class="${cardCls}" data-card="${escHtml(pid)}">
      <div class="pm-card-head">
        <div class="pm-icon-wrap">
          ${iconUrl ? `<img src="${escHtml(iconUrl)}" alt="${escHtml(name)}" onerror="this.remove()" />` : `<span class="pm-icon-fallback">${escHtml(initials)}</span>`}
        </div>
        <div>
          <h3 class="pm-card-title">${escHtml(name)}</h3>
          <p class="pm-card-sub">${escHtml(tag)}</p>
        </div>
      </div>
      <div class="pm-status-row">${statusBadge}<span class="pm-muted">${escHtml(p.activeChannel || 'prod')}</span></div>
      <div class="pm-formats">${formatsHtml}</div>
      ${prog ? `<div class="pm-progress"><div style="width:${Number(prog.percent) || 0}%"></div></div>` : ''}
      <div class="pm-card-foot">
        <span class="pm-muted">${p.hasOsPackage ? escHtml(os.toUpperCase()) : escHtml(t(state.locale, 'noBinary'))}</span>
        <div class="pm-actions">
          ${inst ? `<button type="button" class="pm-btn pm-btn--danger" data-act="uninstall" data-pid="${escHtml(pid)}">${escHtml(t(state.locale, 'uninstall'))}</button>` : ''}
          <button type="button" class="pm-btn pm-btn--accent" data-act="install" data-pid="${escHtml(pid)}">${escHtml(primaryLabel)}</button>
        </div>
      </div>
    </article>`;
  }).join('');

  container.querySelectorAll('[data-fmt]').forEach((btn) => {
    btn.onclick = () => handlers.onToggleFormat(btn.dataset.pid, btn.dataset.fmt);
  });
  container.querySelectorAll('[data-act="install"]').forEach((btn) => {
    btn.onclick = () => handlers.onInstallOrApply(btn.dataset.pid);
  });
  container.querySelectorAll('[data-act="uninstall"]').forEach((btn) => {
    btn.onclick = () => handlers.onUninstall(btn.dataset.pid);
  });
}
