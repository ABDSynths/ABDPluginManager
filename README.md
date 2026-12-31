# ABDSynths Plugin Manager

Gestor de escritorio autónomo (C++20 + CHOC WebView2, 0 % JUCE) para instalar, actualizar y desinstalar los plugins de **ABDSynths** (CLAP, VST3, VST2, AU, Standalone y Factory Banks) con verificación SHA-256.

## Arquitectura
- **Catálogo en vivo:** Consulta `https://ajabadia.es/api/plugins/catalog` (con fallback a `abdsynths.github.io/ABDSynths-releases`, GitHub Raw y caché local offline).
- **Detección en disco:** Escanea las rutas configuradas de CLAP, VST3, VST2, AU, Standalone y `WORKING FOLDER` / `Banks/Factory`.
- **Elevación UAC bajo demanda:** Si una carpeta de sistema requiere permisos de administrador, ejecuta `--apply-job <archivo.json>` mediante `ShellExecuteExW("runas")`.

## Compilación y tests (Windows)
```bat
build.bat
build.bat test
```
El binario autónomo se genera en `build\Release\ABDPluginManager.exe`.
