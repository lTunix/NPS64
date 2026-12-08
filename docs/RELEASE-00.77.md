# NPS64 00.77 / v0.77.0

## English

**Update validation prerelease.** Install the corrected 00.76 PKG manually first, then check for updates to test detection and download of this 00.77 package. The 00.75 updater itself cannot be repaired remotely.

### Updater correction

- Smaller IO buffers and an explicit 1 MiB worker stack prevent stack exhaustion during update checks, existing-PKG verification and downloads.
- Manual installation is required to replace an older application whose updater crashes.

### Emulation and performance

- **Mupen64Plus-Next integration:** Ari64 x86-64 dynamic recompilation, HLE graphics/audio and the Vulkan renderer, with paraLLEl-RSP fallback for unsupported graphics tasks.
- **Substantial game improvements:** PS4 testing confirmed markedly better performance in **Conker’s Bad Fur Day, Army Men and Mario Tennis**, including previously demanding scenes. Performance remains dependent on the game and scene.
- **Asynchronous graphics HLE:** a dedicated worker overlaps display-list processing with emulated CPU execution. Task completion, interrupts and renderer synchronization remain coordinated.
- **Geometry optimizations:** specialized triangle handling, packed Conker lighting and direct stored-vertex emission reduce repeated CPU work. Worker scheduling separates emulation, graphics and background shader compilation.
- **Vulkan integration:** corrected Next option values apply the intended FullSync, VI filtering and native-texture policy. Retains live native / 2× internal resolution and the existing resource guards.
- **PS4 startup reliability:** bounded RSP JIT allocation with independent 16 KiB RW/RX pages, 64 KiB-aligned RDRAM and safe recovery from renderer startup failure.
- **Mario Tennis VC startup:** repair applies only to a strictly identified in-memory ROM copy; the ROM file and save identity are preserved.

### Library and interface

- **Vulkan library:** GPU drawing covers cartridges, artwork, reflections, text, menus and launch animation. The user confirmed the library running at 60 FPS on PS4.
- **Cartridge tower:** stacked 3D cartridges and a textured N64 console, with a clearer left/right layout and readable cover art. A default cover is used when artwork cannot be recovered.
- **Launch animation:** the selected cartridge enters the console, followed by camera zoom and fade into gameplay. A preloaded insertion sound plays at contact without runtime MP3 decoding.
- **Six languages:** English remains the default; Spanish, Japanese, French, German and Brazilian Portuguese are selectable live and remembered. Updated fonts, translated update messages and six README editions are included.
- **Regional artwork:** covers follow each ROM’s regional edition. Improved header/name matching, UTF-8 filenames, catalog handling and cache recovery preserve manual/offline artwork.
- **Pause menu:** corrected row alignment and action mapping.

### Cheats, display and settings

- **SM64 experimental widescreen:** fixes missing geometry around the haunted mansion, with guarded restoration when changing aspect ratio or loading states. The Next implementation preserves the optional per-ROM widescreen feature.
- **GameShark:** bounded parsing of multiple codes, corrected button-triggered handling and restoration of patch-owned values across state and overlay changes.
- **Draw-distance work:** added a translated global Default / Extended setting during development. Ported the guarded SM64 USA Rev 0 coin-formation radius profile to Next, including live enable/disable and restoration after loading a patched state. Other games and objects retain their original behavior.
- Keeps per-game display settings, live native / 2× resolution, configurable metrics, saves, cheats and verified update downloads. Removed the in-app installation roadmap item from every README; PKG installation remains manual.

### Installation and save compatibility

Install **NPS64-by-lTunix-00.77.pkg** to update the original **NPSX00064** application. The public tag **v0.77.0** continues the updater’s version sequence. Saves and preferences use the original public folders under `/data/NPS64`; no ROMs are included.

Normal `.srm` saves retain their format. **Old ParaLLEl-core save states are incompatible with Next**, so keep backups and resume from an in-game save. Test folders are preserved and are not migrated automatically. Close the application and back up both folders before copying saves. The Next test application remains a separate title.

### Validation and remaining work

The user confirmed the latest game optimizations on physical PS4. Packaging retains the accepted emulation/geometry paths and adds the guarded draw-distance hooks to Next and checks native Conker/Mario Tennis results, matched geometry sources, actual RDP policy, ELF/OELF layout, PKG integrity, extracted payload, icon and original SFO identity. Public-mode changes restore the normal save/settings paths and update checks; diagnostic frame capture and GPU timestamps are excluded.

Continue broader and longer-session testing; constant 60 FPS is not guaranteed. For **Majora’s Mask**, the standard Nintendo 64 cartridge edition remains recommended over **GameCube Collector’s Edition**, which showed worse audio and performance in PS4 testing.

## Español

**Versión de prueba del actualizador.** Instala manualmente el PKG 00.76 corregido y después busca actualizaciones para probar la detección y descarga de este paquete 00.77. El actualizador instalado de 00.75 no puede corregirse desde GitHub.

### Corrección del actualizador

- Búferes de E/S más pequeños y una pila explícita de 1 MiB evitan agotar la pila al buscar actualizaciones, verificar un PKG existente o descargarlo.
- Si el actualizador instalado se cierra, esta corrección se instala manualmente.

### Emulación y rendimiento

- **Integración de Mupen64Plus-Next:** recompilación dinámica Ari64 x86-64, gráficos/audio HLE y renderizador Vulkan, con paraLLEl-RSP como alternativa para tareas gráficas no compatibles.
- **Mejoras importantes en juegos:** las pruebas en PS4 confirmaron un rendimiento considerablemente mejor en **Conker’s Bad Fur Day, Army Men y Mario Tennis**, incluidas escenas antes exigentes. El resultado depende del juego y la escena.
- **Gráficos HLE asíncronos:** un hilo dedicado solapa las listas de dibujo con la ejecución de la CPU emulada, coordinando la finalización, las interrupciones y la sincronización del renderizador.
- **Geometría optimizada:** especialización de triángulos, iluminación empaquetada de Conker y emisión directa de vértices almacenados para reducir trabajo repetido. Distribución de hilos de emulación, gráficos y compilación de shaders.
- **Integración Vulkan:** valores de opciones Next corregidos para aplicar FullSync, filtro VI y política de texturas nativas. Conserva el cambio de resolución interna nativa / 2× en vivo y las protecciones de recursos.
- **Arranque fiable en PS4:** memoria JIT RSP acotada, páginas RW/RX independientes de 16 KiB, RDRAM alineada a 64 KiB y recuperación segura ante fallos de inicio del renderizador.
- **Arranque de Mario Tennis VC:** reparación limitada a una ROM identificada estrictamente y aplicada a su copia en memoria; conserva el archivo y la identidad de las partidas.

### Biblioteca e interfaz

- **Biblioteca Vulkan:** dibuja por GPU cartuchos, carátulas, reflejos, textos, menús y animaciones. El usuario confirmó su funcionamiento a 60 FPS en PS4.
- **Torre de cartuchos:** cartuchos 3D apilados y consola N64 texturizada, distribución más clara entre izquierda y derecha y carátulas nítidas. Usa la carátula predeterminada cuando no puede recuperar otra.
- **Animación de inicio:** inserción del cartucho, acercamiento de cámara y fundido al juego. Sonido precargado al hacer contacto, sin decodificar MP3 durante la animación.
- **Seis idiomas:** inglés predeterminado, español, japonés, francés, alemán y portugués de Brasil, seleccionables en vivo y persistentes. Incluye fuentes, mensajes de actualización y seis README traducidos.
- **Carátulas regionales:** selección según la edición de cada ROM, mejor identificación por cabecera/nombre, nombres UTF-8, catálogo y recuperación de caché, conservando imágenes manuales y sin conexión.
- **Menú de pausa:** alineación y correspondencia de acciones corregidas.

### Trucos, imagen y ajustes

- **Pantalla ancha experimental de SM64:** corrige la desaparición de geometría en la mansión y restaura los valores de forma protegida al cambiar formato o cargar estados. La implementación Next conserva la función opcional por ROM.
- **GameShark:** lectura acotada de múltiples códigos, corrección de trucos activados por botón y restauración de valores propios al cambiar estados o superposiciones.
- **Distancia de dibujado:** durante el desarrollo se añadió el ajuste global traducido Predeterminada / Ampliada. Se porta a Next el perfil protegido de formaciones de monedas de SM64 USA Rev 0, con activación/desactivación en vivo y restauración al cargar un estado modificado. Los demás juegos y objetos conservan su comportamiento.
- Conserva ajustes por juego, resolución nativa / 2× en vivo, métricas configurables, partidas, trucos y descargas verificadas. Se elimina de todos los README el punto pendiente de instalar desde la app; el PKG se instala manualmente.

### Instalación y compatibilidad de partidas

Instala **NPS64-by-lTunix-00.77.pkg** para actualizar la aplicación original **NPSX00064**. El tag **v0.77.0** mantiene la secuencia del actualizador. Las partidas y preferencias utilizan las carpetas públicas originales de `/data/NPS64`. No se incluyen ROMs.

Las partidas normales `.srm` conservan su formato. **Los estados del antiguo núcleo ParaLLEl no son compatibles con Next**: guarda un respaldo y continúa desde una partida del propio juego. Las carpetas de prueba se conservan y no se migran automáticamente. Cierra la aplicación y respalda ambas carpetas antes de copiar partidas. La app de prueba Next conserva su identidad independiente.

### Validación y pendientes

El usuario confirmó las últimas optimizaciones en PS4 física. El empaquetado conserva las rutas de emulación/geometría aceptadas y añade los enlaces protegidos de distancia a Next y verifica resultados nativos de Conker/Mario Tennis, coincidencia de fuentes de geometría, política RDP real, mapeo ELF/OELF, integridad del PKG, extracción, icono e identidad SFO original. El modo público recupera las rutas normales de partidas/ajustes y el actualizador; excluye capturas diagnósticas y consultas de tiempo GPU.

Continuar pruebas prolongadas y de más juegos; no se garantizan 60 FPS constantes. Para **Majora’s Mask**, se mantiene la recomendación de la versión normal de cartucho de Nintendo 64 frente a **GameCube Collector’s Edition**, por sus problemas de audio y rendimiento observados en PS4.
