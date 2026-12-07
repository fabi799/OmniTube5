# Manual de Usuario — OmniTube 5

**OmniTube 5 — Professional Guitar Workstation** (Windows 10/11 x64)

---

## 1. Instalación, datos de usuario y desinstalación

- **Instalación (sin permisos de administrador)**: ejecuta `Install-OmniTube5.cmd` o `powershell -ExecutionPolicy Bypass -File .\install.ps1` desde el paquete instalador. Por defecto se instala en `%LOCALAPPDATA%\Programs\OmniTube5\`, crea el acceso directo en el Menú Inicio y registra la aplicación en *Aplicaciones instaladas*.
- **Versión portable**: descomprime `OmniTube5-<versión>-win-x64-portable.zip` en cualquier carpeta y ejecuta `OmniTube5.exe`.
- **Protección estricta de datos de usuario**: toda tu configuración, escenas de OmniTube, grabaciones, perfiles de guitarra, bindings MIDI e historial de práctica se guardan en `%LOCALAPPDATA%\OmniTube5\`, completamente separados de los ejecutables.
- **Presets originales de AmpliTube 5**: OmniTube 5 accede a `Documentos\IK Multimedia\AmpliTube 5\Presets` exclusivamente en **modo solo lectura**. Nunca modifica ni borra tus presets originales.
- **Desinstalación**: ejecuta `uninstall.ps1` (o desinstala desde Windows). Por defecto elimina únicamente los binarios instalados y **conserva intacto** `%LOCALAPPDATA%\OmniTube5\`. Solo borra datos de usuario si indicas explícitamente `-RemoveUserData`.
- **Aviso de Windows SmartScreen**: al tratarse de un proyecto personal sin certificado Authenticode comercial de confianza pública, Windows SmartScreen puede mostrar un aviso preventivo la primera vez; verifica siempre el hash `SHA256SUMS.txt`.

---

## 2. Conexión de audio y aislamiento Guitarra / Micrófono (Behringer UMC204HD)

1. Conecta tu guitarra en la entrada `INST` (por ejemplo, `IN 1` o `IN 2`) de tu **Behringer UMC204HD** con el selector `INST` activado.
2. Si usas monitorización por software a través de AmpliTube 5 en OmniTube, gira el mando `MIX` de la UMC204HD completamente hacia `PB` para evitar doble monitorización.
3. En OmniTube 5, abre **Ajustes de audio...** en la barra superior para seleccionar **ASIO** (`UMC ASIO Driver`, recomendado para baja latencia) o **WASAPI**.
4. **Aislamiento de micrófono**: si tienes un micrófono conectado en la otra entrada de la tarjeta, elige en el selector **Entrada Guitarra:** (en la barra superior o en *Ajustes*) **únicamente** el canal físico de tu guitarra (`IN 1` o `IN 2`). Tanto **OmniTune** como **AmpliTube 5 VST3** recibirán solo esa entrada.
5. **Seguridad inicial**: OmniTube 5 arranca siempre con **MUTE DE EMERGENCIA** activo. Comprueba el nivel de entrada DI antes de desactivar el MUTE.

---

## 3. Flujo con AmpliTube 5 y «Mis sonidos»

1. En la pestaña **Rig / AmpliTube**, pulsa **Cargar AmpliTube 5 VST3** y después **Abrir editor AmpliTube**.
2. Selecciona o ajusta tu preset directamente en el editor oficial de AmpliTube 5.
3. En el formulario **Guardar sonido en OmniTube**, pon un nombre, categoría, afinación y notas, y pulsa **Guardar sonido en OmniTube**. OmniTube captura el estado VST3 opaco completo y lo valida con `SHA-256` sin tocar el archivo original de AmpliTube.
4. Desde la pestaña **Mis sonidos** puedes filtrar, marcar favoritos, duplicar, exportar/importar paquetes de escenas y cargar cualquier sonido al instante.
5. **AmpliTube Standalone**: si prefieres abrir la aplicación independiente, pulsa **Abrir AmpliTube Standalone**; OmniTube libera primero la tarjeta de sonido y te permite recuperarla con **Recuperar audio**.
6. **Modo Seguro automático**: si un plugin falla o cierra inesperadamente la aplicación, el siguiente arranque entra en **Modo Seguro** (sin recargar automáticamente la escena sospechosa y en MUTE), permitiéndote recuperar la última escena validada o continuar sin plugin.

---

## 4. Módulos integrados

- **Inicio**: resumen real de dispositivo de audio, API, latencia, estado VST3, escena activa, afinador compacto, guitarra activa y acceso rápido al metrónomo.
- **OmniTune**: afinador cromático basado en DSP YIN/MPM (MIT) con aguja amortiguada, estroboscopio digital en tiempo real, 18 afinaciones predefinidas, *Tuner Mute* y tono de referencia seguro.
- **Práctica y Grabación**: metrónomo por reloj de muestras con *Speed Trainer* y sincronización de tempo hacia AmpliTube VST3, reproductor de *backing tracks* (WAV/FLAC/OGG/MP3) con bucles A-B y velocidad 0.5x–1.5x, grabador simultáneo **DI mono + Wet estéreo** (WAV 24/32 bits sin bloqueo en el hilo de audio) y registro manual de sesiones.
- **Tone Lab y Guitarra**: analizador FFT calibrado a 0 dBFS (ventanas Hann y Blackman-Harris), espectrograma, osciloscopio disparado, medidor de ruido/zumbido 50 Hz, medidor de sustain T20/T40, comparador de pastillas HSS con igualación RMS, asistente de quintaje en traste 12 (indicando dirección sin inventar número de vueltas), calculadora física de tensión (Mersenne) y perfiles de guitarra.
- **Estudio y Teoría**:
  - *Looper y Reamping*: looper estéreo de 60 s con sincronización al compás, Undo y exportación WAV 24-bit; reamping offline no destructivo de pistas DI a través del VST3 activo.
  - *MIDI y Expresión*: soporte de pedaleras/controladores MIDI con *MIDI Learn* (CC/PC) y métricas cuantitativas de *bends*, *vibrato* y precisión rítmica.
  - *Mástil y Teoría*: diapasón interactivo (diestro/zurdo) adaptado a cualquier afinación, 12 escalas/modos, 10 acordes/arpegios, ventanas CAGED, digitaciones tocables y favoritos.

---

## 5. Actualizaciones seguras y recuperación (Rollback)

En **Ajustes -> Actualizaciones y Rendimiento**:
- OmniTube 5 funciona **100 % sin conexión a Internet**.
- Las actualizaciones remotas exigen **HTTPS**, firma criptográfica **ECDSA P-256** sobre el manifiesto y verificación de integridad **SHA-256** del paquete ZIP.
- Si utilizas un repositorio privado, puedes guardar un token de **solo lectura** en **Windows Credential Manager** (nunca se guarda en texto plano ni en el repositorio).
- **Protección de audio**: OmniTube nunca reinicia automáticamente mientras grabas, usas el Looper o hay audio activo sin MUTE. Por defecto utiliza **Instalar al cerrar**, aplicando la actualización solo tras liberar el audio y cerrar el plugin VST3.
- **Rollback manual**: antes de reemplazar binarios se guarda copia en `<CarpetaInstalación>\rollback\<versión>\`. Puedes restaurar una versión anterior desde la pestaña de Actualizaciones o copiando manualmente esos binarios de vuelta; las migraciones de configuración conservan además copias `settings.schema1.bak.json` en `%LOCALAPPDATA%\OmniTube5\config\`.

---

## 6. Atajos de teclado globales

| Atajo | Acción |
|---|---|
| `Ctrl+M` o `F12` | Activar / desactivar **MUTE DE EMERGENCIA** |
| `Ctrl+1` .. `Ctrl+8` | Cambiar directamente entre las 8 pestañas |
| `F2` | Abrir / enfocar el editor nativo de **AmpliTube 5** |
| `Ctrl+Shift+C` | Activar / desactivar **Modo compacto** |
| `Ctrl+Shift+L` | Activar / desactivar **Modo bajo consumo visual (10 Hz)** |


## 10. Pestaña OmniTabs (`Ctrl+9`) — Tablaturas interactivas y reproducción sincronizada

1. **Importar partituras**: pulsa `+ Importar Tab` o arrastra un archivo `.gp`, `.gpx`, `.gp5`, `.gp4`, `.gp3`, `.musicxml`, `.xml` o `.mxl` sobre el escenario central. OmniTube 5 guarda una copia interna en `%LOCALAPPDATA%\OmniTube5\omnitabs\scores\` y nunca modifica tus archivos originales.
2. **Probar sin archivos propios**: pulsa `Cargar Demo` para abrir el riff original multi-pista (`Lead Guitar` + `Electric Bass`).
3. **Controles de lectura y práctica**: selecciona pista, alterna vista `Página`/`Horizontal`, lienzo `Oscuro`/`Claro`, zoom (`60%`–`160%`), velocidad (`50%`–`150%`), **Bucle A-B** por compases y **Speed Trainer** (+5 % cada 2 bucles).
4. **Tocar encima de la grabación original**:
   - **Audio Local (Post-VST3)**: carga un archivo WAV/FLAC/MP3/OGG local con `Cargar Audio Local...`; se reproduce en el bus post-VST3 para que tu guitarra siga sonando a través de **AmpliTube 5 VST3**. Puedes usar `Alinear (DTW)` para proponer puntos de sincronización y ajustarlos en `EDITOR SYNC MAP`.
   - **YouTube IFrame Oficial**: pega una URL o ID de YouTube (11 caracteres) y pulsa `Cargar YouTube` para abrir el reproductor oficial visible junto a la partitura y sincronizarlo mediante `SyncMap`.
5. **Escena de AmpliTube por canción**: elige tu escena en `ESCENA AMPLI / RIG` y pulsa `Cargar Escena` para preparar tu sonido al instante.
