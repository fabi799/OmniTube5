# Referencias técnicas y licencias — OmniTabs (`OMNITABS_SPEC.md`)

Evaluación acotada realizada el 2026-12-07 para el módulo integrado **OmniTabs** (`OT-00`..`OT-09`) dentro de **OmniTube 5**. Todas las copias locales de consulta residen bajo `references/omnitabs/` (excluido de Git mediante `.gitignore`).

## 1. Paquetes fijados reutilizados en tiempo de compilación / ejecución

| Paquete | Versión exacta | Fuente oficial | SHA-256 verificado | Licencia exacta | Uso en OmniTabs |
|---|---|---|---|---|---|
| **`@coderline/alphatab`** | `1.9.0` | `https://registry.npmjs.org/@coderline/alphatab/-/alphatab-1.9.0.tgz` | `e9e9b795f9803fda6cf00c0e6c8cb412c6e1033fb7979fc1bc40c1e1ecccaf35` | `MPL-2.0` | Motor de parseo y renderizado interactivo de tablaturas Guitar Pro (`.gp`, `.gpx`, `.gp5`, `.gp4`, `.gp3`) y MusicXML, sintetizador integrado (`alphaSynth`) y sincronización por `FlatSyncPoint` / `IExternalMediaHandler`. |
| **Bravura (SMuFL)** (incluida en `@coderline/alphatab` `1.9.0`) | Incluida en `1.9.0` | `package/dist/font/Bravura.woff2` | Verificado en tarball `1.9.0` | `OFL-1.1` (`Bravura-OFL.txt`) | Tipografía musical SMuFL local sin CDN externo. |
| **Sonivox SoundFont** (incluida en `@coderline/alphatab` `1.9.0`) | Incluida en `1.9.0` | `package/dist/soundfont/sonivox.sf2` | Verificado en tarball `1.9.0` | `Apache-2.0` (`package/dist/soundfont/LICENSE`) | Banco GM local para reproducción con sintetizador alphaTab en modo offline. |
| **`Microsoft.Web.WebView2`** | `1.0.2903.40` | `https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.2903.40` | `ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74` | `BSD-3-Clause` (Microsoft WebView2 SDK) | Headers nativos (`WebView2.h`, `WebView2EnvironmentOptions.h`) y cargador estático (`WebView2LoaderStatic.lib`) usados por `juce::WebBrowserComponent` de JUCE 9.0.6 en Windows x64. |

## 2. Repositorios de referencia evaluados (solo consulta, excluidos de Git)

| Repositorio | URL oficial | Commit exacto auditado | Licencia verificada | Qué se consulta / reutiliza conceptualmente | Decisión |
|---|---|---|---|---|---|
| **CoderLine/alphaTab** | `https://github.com/CoderLine/alphaTab` | `f9a29decf88845006aa05d5dbe76b6ec30c18f24` | `MPL-2.0` | API de sincronización (`FlatSyncPoint` con clave `barOccurence`, `updateSyncPoints()`, `IExternalMediaHandler`, `playerPositionChanged`, `beatMouseDown`). | **ADOPTAR** artefacto oficial precompilado `1.9.0` vía WebView2 diferido. |
| **louislam/its-mytabs** | `https://github.com/louislam/its-mytabs` | `92611c8d43e7ff9e00788402e68dc9dee0aabe4b` | `MIT` | Referencia UX de biblioteca local de tablaturas con búsqueda rápida, favoritos y vista de partitura limpia. | **Solo referencia UX** (no se incorpora Node/Vue). |
| **teaqu/guitar-pro-youtube-sync** | `https://github.com/teaqu/guitar-pro-youtube-sync` | `fa6a05ae9e90c0ee44ace5b8e45c8190db742761` | `MIT` | Patrón de sincronización entre alphaTab y YouTube IFrame Player oficial mediante puntos de anclaje por compás (`syncPoints`). | **Solo referencia de arquitectura** (implementación propia en C++20 + JS). |

## 3. Auditoría legal de proveedores externos de tablaturas y audio

- **Songsterr y Ultimate Guitar**: verificados en documentación pública; **no** ofrecen API pública oficial de descarga/exportación de tablaturas para aplicaciones de terceros, y el *scraping* o ingeniería inversa de APIs privadas incumple sus términos de servicio. Por ello OmniTabs **no** realiza scraping ni usa endpoints privados: ofrece búsqueda instantánea en la biblioteca local, importación autorizada de archivos del usuario (`.gp/.gpx/.gp5/.gp4/.gp3/.musicxml/.xml/.mxl`) y enlaces honestos que abren la búsqueda en el navegador del usuario (`AuthorizedLinkOnly`).
- **YouTube**: se integra exclusivamente mediante el **YouTube IFrame Player API oficial**, con reproductor visible (`>= 300×170 px`), sin descarga, sin extracción de audio, sin `yt-dlp` y sin ocultar el vídeo. La búsqueda integrada en YouTube usa la **YouTube Data API v3 oficial** únicamente si el usuario configura su propia API Key en Windows Credential Manager (`OmniTube5/YouTubeDataApiKey`).
- **MusicBrainz**: API pública oficial v2 con `User-Agent` identificativo y respeto a límites de tasa, opcional para enriquecer metadatos (artista/título/álbum).
