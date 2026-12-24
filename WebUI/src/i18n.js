export const I18N = {
  es: {
    online: 'En línea',
    offline: 'Caché local',
    updateAll: 'Actualizar todos',
    refresh: 'Refrescar',
    settings: 'Rutas',
    searchPlaceholder: 'Buscar plugin...',
    tabs: {
      all: 'Todos',
      installed: 'Instalados',
      updates: 'Actualizaciones',
      synth: 'Sintetizadores',
      host: 'Workstation & Modular',
      tool: 'Utilidades',
    },
    install: 'Instalar',
    update: 'Actualizar',
    apply: 'Aplicar formatos',
    uninstall: 'Desinstalar',
    installedLabel: 'Instalado',
    availableLabel: 'Disponible',
    updateBadge: 'Actualización',
    noBinary: 'Sin binario para este SO',
    settingsTitle: 'Rutas de Instalación',
    saveSettings: 'Guardar rutas',
    close: 'Cerrar',
    browse: 'Examinar...',
    empty: 'No hay plugins que coincidan con el filtro actual.',
    newManager: 'Hay una nueva versión de ABDSynths Plugin Manager disponible:',
    downloadManager: 'Descargar actualización',
  },
  en: {
    online: 'Online',
    offline: 'Local cache',
    updateAll: 'Update all',
    refresh: 'Refresh',
    settings: 'Folders',
    searchPlaceholder: 'Search plugin...',
    tabs: {
      all: 'All',
      installed: 'Installed',
      updates: 'Updates',
      synth: 'Synthesizers',
      host: 'Workstation & Modular',
      tool: 'Utilities',
    },
    install: 'Install',
    update: 'Update',
    apply: 'Apply formats',
    uninstall: 'Uninstall',
    installedLabel: 'Installed',
    availableLabel: 'Available',
    updateBadge: 'Update available',
    noBinary: 'No binary for this OS',
    settingsTitle: 'Installation Folders',
    saveSettings: 'Save folders',
    close: 'Close',
    browse: 'Browse...',
    empty: 'No plugins match the current filter.',
    newManager: 'A new version of ABDSynths Plugin Manager is available:',
    downloadManager: 'Download update',
  },
};

export function t(locale, key) {
  const dict = I18N[locale] || I18N.es;
  const parts = key.split('.');
  let cur = dict;
  for (const p of parts) cur = cur?.[p];
  return cur ?? key;
}
