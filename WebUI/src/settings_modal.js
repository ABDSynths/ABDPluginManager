import { escHtml, invokeBridge } from './bridge.js';
import { t } from './i18n.js';

const FOLDER_FIELDS = [
  { key: 'clapDir', label: 'CLAP' },
  { key: 'vst3Dir', label: 'VST3' },
  { key: 'vst2Dir', label: 'VST2' },
  { key: 'auDir', label: 'AudioUnit (macOS)' },
  { key: 'standaloneDir', label: 'Standalone' },
  { key: 'banksDir', label: 'Banks / Working Folder' },
];

export function openSettingsModal(modal, bodyEl, config, locale) {
  const os = config?.os || 'windows';
  bodyEl.innerHTML = FOLDER_FIELDS.filter((f) => f.key !== 'auDir' || os === 'macos').map((f) => `
    <label class="pm-field">
      <span class="pm-muted">${escHtml(f.label)}</span>
      <div class="pm-field-row">
        <input class="pm-input" data-cfg-key="${escHtml(f.key)}" value="${escHtml(config?.[f.key] || '')}" />
        <button type="button" class="pm-btn" data-browse-key="${escHtml(f.key)}">${escHtml(t(locale, 'browse'))}</button>
      </div>
    </label>
  `).join('');

  bodyEl.querySelectorAll('[data-browse-key]').forEach((btn) => {
    btn.onclick = async () => {
      const key = btn.dataset.browseKey;
      const input = bodyEl.querySelector(`[data-cfg-key="${key}"]`);
      const res = await invokeBridge('pickFolder', { initialPath: input?.value || '' });
      if (res?.ok && res.path && input) input.value = res.path;
    };
  });

  if (typeof modal.showModal === 'function') modal.showModal();
}

export async function saveSettingsFromModal(modal, bodyEl, state) {
  const payload = { channel: state.config.channel, locale: state.locale };
  bodyEl.querySelectorAll('[data-cfg-key]').forEach((input) => {
    payload[input.dataset.cfgKey] = input.value.trim();
  });
  await invokeBridge('saveSettings', payload);
  if (typeof modal.close === 'function') modal.close();
}
