export async function invokeBridge(method, payload = {}) {
  if (typeof window.abdMgrInvoke === 'function') {
    const raw = await window.abdMgrInvoke(method, JSON.stringify(payload));
    try {
      return typeof raw === 'string' ? JSON.parse(raw) : raw;
    } catch {
      return { ok: false, error: 'Invalid bridge response' };
    }
  }
  return { ok: false, error: 'Native bridge unavailable' };
}

export function subscribeBridgeEvents(handler) {
  if (window.__ABD_PM_EVENTS__ && typeof window.__ABD_PM_EVENTS__.subscribe === 'function') {
    return window.__ABD_PM_EVENTS__.subscribe(handler);
  }
  return () => {};
}

export function escHtml(str) {
  return String(str ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}
