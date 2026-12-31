<p align="center"><img src="../../media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="260"></p>

# Manual de RVW OS

[Português](pt.md) · [English](en.md) · **Español** · [Página del proyecto](https://rvwierzba.github.io/RVW-OS/es/)

- [Instalar](#instalar)
- [Usar](#usar)
- [Atajos de teclado](#atajos-de-teclado)
- [Programas](#programas)
- [Terminal](#terminal)
- [Linux y Docker](#linux-y-docker)
- [Cuenta de Google](#cuenta-de-google)
- [Antivirus](#antivirus)
- [Actualizar](#actualizar)
- [Resolver problemas](#resolver-problemas)
- [Compilar](#compilar)
- [Dónde está cada parte](#dónde-está-cada-parte)
- [Publicar una versión](#publicar-una-versión)
- [Traer correcciones de LiberNT](#traer-correcciones-de-libernt)

## Instalar

### Qué necesita

| | Mínimo | Recomendado |
|---|---|---|
| Procesador | 64 bits (amd64) | 4 núcleos |
| Memoria | 3 GB | 4 GB o más |
| Disco | 20 GB | 32 GB o más |
| Firmware | UEFI o BIOS | UEFI, con Secure Boot desactivado |
| Internet | No | Sí, para actualizaciones |

<sub>\* Proyecto nuevo, en evolución. Haga una copia de seguridad antes de instalarlo en un disco con archivos suyos.</sub>

### Paso a paso

1. Descargue [RVW-OS.iso](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso). Para comprobar el archivo, compare el resultado de `certutil -hashfile RVW-OS.iso SHA256` con `RVW-OS.iso.sha256`, publicado en la misma versión.
2. Grábela en un USB con [Rufus](https://rufus.ie), o monte la ISO como DVD en la máquina virtual.
3. Arranque desde ella. El sistema se abre directamente de la ISO, sin tocar su disco, para que lo pruebe.
4. Abra **Install RVW OS** en el escritorio y elija el idioma y el teclado. El instalador cambia de idioma al momento.
5. Elija el disco o la partición. No se borra nada hasta que haga clic en **Instalar**.
6. Dé un nombre al equipo y cree la cuenta. Con la contraseña en blanco, el sistema entra solo.
7. Confirme que hizo la copia de seguridad, haga clic en **Instalar** y, al final, en **Reiniciar**. Retire el USB.

![Instalador](../assets/setup.png)

En el primer arranque los [programas](#programas) se instalan solos. El asistente pregunta solo dos cosas: si quiere entrar con Google y si quiere la aplicación Google Antigravity. Para abrirlo después, busque **Componentes opcionales** en el menú Inicio.

Después aparece, una sola vez, la pantalla de **bienvenida**. Dice si el antivirus ya está protegiendo el equipo y lleva al tema, a los programas y a la cuenta. Para verla de nuevo, pulse `Win+R` y escriba `rvwwelcome`.

![Bienvenida](../assets/welcome.png)

### Máquina virtual

- **VirtualBox:** tipo *Windows 11 (64-bit)*, EFI activado, 4 GB de memoria, disco SATA de 32 GB.
- **VMware:** *Windows 10 x64*, firmware UEFI, Secure Boot desactivado.
- **Hyper-V:** Generación 2, Secure Boot desactivado.
- **QEMU:** `qemu-system-x86_64 -machine q35 -accel kvm -cpu host -smp 4 -m 4096 -bios OVMF.fd -cdrom RVW-OS.iso -hda disco.qcow2`. Sin aceleración (`-accel tcg`), use `-cpu max,-avx2,-avx,-fma,-f16c`: la emulación de AVX de QEMU 8.2 hace fallar el compositor de ventanas.

## Usar

- **Dock:** haga clic en un icono para abrirlo; el punto de abajo indica que el programa está abierto. Todo programa instalado se ancla una vez. Clic derecho para desanclar.
- **Tema:** **Configuración → Personalización → Tema**. Son dos, **Dark** y **Light**. El cambio afecta a ventanas, menús, barras de título, Dock y el fondo de RVW OS; si usa una imagen suya, se queda.
- **Fondo de pantalla:** **Configuración → Personalización → Fondo**. Incluye seis imágenes.
- **Puntero:** **Configuración → Accesibilidad → Estilo del puntero del ratón**. El predeterminado es el negro; también hay blanco e invertido.
- **Idioma:** **Configuración → Hora e idioma → Idioma y región**. Cierre la sesión y vuelva a entrar para terminar.
- **Atajos:** están todos en [Atajos de teclado](#atajos-de-teclado).
- **Botón derecho en un programa:** **Ejecutar** y **Ejecutar como administrador**. En el Escritorio, en el menú Inicio, en Orbit Explorer y en el Dock.
- **Apagar:** menú Inicio, botón de la esquina inferior: Apagar, Reiniciar, Cerrar sesión y Bloquear.
- **Escritorio:** empieza solo con la Papelera, Este equipo y el Panel de control. Los programas están en el Dock y en el menú Inicio.

![Configuración](../assets/settings.png)

## Atajos de teclado

Funcionan como en Windows.

| Teclas | Qué hacen |
| --- | --- |
| `Win` o `Ctrl+Esc` | Menú Inicio |
| `Win+S`, `Win+Q` | Buscar programas y archivos |
| `Win+Shift+S`, `Print Screen` | Capturar una parte de la pantalla: arrastre para elegir el área, haga clic en una ventana o pulse `Enter` para la pantalla completa |
| `Win+Print Screen` | Capturar la pantalla completa de una vez |
| `Win+V` | Historial del portapapeles |
| `Win+Tab` | Ver todas las ventanas abiertas |
| `Alt+Tab` | Cambiar de ventana |
| `Alt+F4` | Cerrar la ventana; en el Escritorio, apagar |
| `Alt+Espacio` | Menú de la ventana |
| `Win+L` | Bloquear el equipo |
| `Ctrl+Alt+Supr` | Bloquear, cerrar sesión, cambiar la contraseña o abrir el Administrador de tareas |
| `Ctrl+Shift+Esc` | Administrador de tareas |
| `Win+D`, `Win+M` | Mostrar el Escritorio, minimizar todo |
| `Win+Inicio` | Minimizar todas menos la ventana actual |
| `Win+flechas` | Acoplar la ventana a una mitad o a un cuarto, maximizar y minimizar |
| `Win+Z` | Elegir la división de la pantalla: mitades, tercios, cuartos |
| `Win+Ctrl+T` | Mantener la ventana siempre visible; otra vez para soltarla |
| `Win+.` | Emojis, directo en el texto que está escribiendo |
| `Win+Shift+C` | Tomar el color de cualquier punto de la pantalla; el código se copia |
| `Win+1` a `Win+9` | Abrir el programa de esa posición del Dock |
| `Win+E`, `Win+R`, `Win+I` | Orbit Explorer, Ejecutar, Configuración |
| `Win+A`, `Win+N` | Ajustes rápidos, notificaciones y calendario |
| `Win+X` | Herramientas del sistema |
| `Win+P`, `Win+U`, `Win++` | Pantalla, Accesibilidad, Lupa |
| `Win+Espacio` | Cambiar el idioma del teclado |

Las capturas se copian y también se guardan en **Imágenes → Screenshots**. El historial de `Win+V` guarda hasta 25 elementos, solo en la memoria: desaparece al cerrar la sesión, y las contraseñas copiadas de un gestor de contraseñas quedan fuera.

![Todas las ventanas abiertas](../assets/windows.png)

### Dividir la pantalla

- **Arrastre la ventana a un lado o a una esquina.** Ocupa esa parte, y las otras ventanas aparecen en el espacio libre para que elija la que va allí. `Esc` o un clic fuera las descarta.
- **Arrastre hasta lo alto de la pantalla** y suelte sobre una de las divisiones que aparecen. También aparecen con `Win+Z` y con el puntero quieto en el botón verde de maximizar.
- **Cambie el tamaño de una y la vecina la sigue:** arrastre el borde entre las dos.
- **Sacuda la ventana** por la barra de título para minimizar las demás; sacuda otra vez para traerlas de vuelta.

![Elección de la ventana para el otro lado](../assets/snap.png)

El **Editor del Registro** se abre con `Win+R` y `regedit`.

En una **máquina virtual**, el equipo anfitrión puede quedarse con algunas teclas. En VMware, use `Ctrl+Alt+Insert` en lugar de `Ctrl+Alt+Supr`; `Win+L` bloquea el anfitrión.

## Programas

| Programa | Predeterminado para | Origen |
|---|---|---|
| Firefox | http, https, HTML y PDF | mozilla.org |
| OnlyOffice | Documentos; guarda en `.docx`, `.xlsx`, `.pptx` | github.com/ONLYOFFICE |
| Media Player Classic (MPC-HC) | Audio y vídeo | github.com/clsid2/mpc-hc |
| Orbit Explorer | Carpetas y discos | github.com/danny19862025/orbit-file-manager |
| WhatsApp | Mensajes y llamadas | web.whatsapp.com, en el Firefox del sistema |
| Logseq Note | Notas, diarios y páginas enlazadas entre sí | github.com/logseq/logseq |
| Fotos | `.png`, `.jpg`, `.bmp`, `.gif`, `.tif`, `.ico` | Parte de RVW OS |
| WinRVW | `.rar`, `.zip`, `.7z`, `.tar`, `.gz` | Parte de RVW OS |
| Google Drive | Sus archivos de Google como un disco | dl.google.com |
| Antigravity CLI | Inteligencia artificial en el Terminal, con el comando `agy` | github.com/google-antigravity |
| Google Antigravity (opcional) | Inteligencia artificial; entre con su cuenta de Google | antigravity.google |

Las bibliotecas que piden muchos programas también se instalan solas: Visual C++, .NET mediante Wine Mono, códecs de FFmpeg y PowerShell 7. Google Drive, Visual C++ y Wine Mono se descargan de su fabricante en la primera conexión a internet; el resto viene en la ISO. La escritura en japonés se instala solo cuando el idioma del sistema es el japonés. Cada paquete se comprueba por firma digital o SHA-256 antes de instalarse.

**Orbit Explorer.** Es el explorador de archivos. Se abre con `Win+E`, con su icono en el Dock, desde **Este equipo**, desde la Papelera y desde cualquier carpeta. Cada carpeta nueva se abre en una pestaña de la misma ventana. En los equipos con 3 GB de memoria o más ya está listo desde el inicio de sesión, y la ventana se abre al momento; cerrarla solo la oculta. Para desactivarlo, use **Configuración → Aplicaciones → Inicio**.

- `Espacio` muestra el archivo sin abrirlo, `Ctrl+T` abre una pestaña, `Ctrl+\` divide la ventana, `Ctrl+K` busca en todos los discos y `Ctrl+H` muestra los elementos ocultos.
- En el botón derecho están el antivirus, WinRVW y **Más opciones del sistema**, con los comandos de los programas instalados y, en un disco, **Formatear**.
- **Ver** cambia entre cuadrícula, detalles, columnas y árbol. La **Zona de espera** guarda archivos de varias carpetas para soltarlos todos a la vez.
- El tema sigue al del sistema. Otros temas y paquetes de iconos están en el engranaje.
- Se actualiza junto con RVW OS.

Es el único explorador del sistema: Este equipo, el Panel de control, las conexiones de red, las fuentes, las impresoras, las herramientas administrativas, los archivos ZIP y la búsqueda (`Win+F`) se abren en él. Solo las ventanas de los programas para abrir y guardar archivos siguen siendo las del sistema.

![Orbit](../assets/orbit.png)

**Antigravity CLI.** Abra el Terminal, vaya a la carpeta de su proyecto y escriba `agy`. La primera vez abre Firefox para que entre con su cuenta de Google. `agy --help` muestra los comandos. El programa está en `%LOCALAPPDATA%\agy\bin` y se actualiza solo.

**Logseq Note.** Es Logseq con el nombre y el icono de bloc de notas de RVW OS, y el único programa de texto del sistema. Escriba en viñetas, enlace una página con otra con `[[nombre]]` y use el diario del día. Se actualiza solo. Sus autores aún llaman beta a la versión 2 de Logseq: exporte de vez en cuando lo importante.

Logseq guarda todo en sus propias páginas y no abre archivos sueltos. Por eso, un doble clic en un `.txt`, `.ini` o `.log` abre una ventana de texto sencilla, con buscar y reemplazar, zoom e impresión. Conserva la codificación y el fin de línea del archivo.

![Ventana de texto](../assets/note.png)

**WhatsApp.** Es WhatsApp Web en una ventana propia, con botón en el Dock y sin barra de navegador. Para entrar, abra WhatsApp en el teléfono, toque **Dispositivos vinculados → Vincular un dispositivo** y apunte al código de la pantalla. Las funciones son las que WhatsApp ofrece en la web para Firefox. La empresa distribuye su programa para Windows solo por Microsoft Store, que RVW OS no tiene; este no está hecho ni mantenido por WhatsApp. El icono viene del propio sitio, en la primera conexión a internet.

**Fotos.** Abre las imágenes con doble clic. Las flechas pasan a las otras de la carpeta, la rueda del ratón hace zoom, `Ctrl+R` gira, `Ctrl+E` edita en Paint, `Supr` envía a la Papelera, `F5` inicia la presentación y `F11` usa la pantalla completa.

![Fotos](../assets/photos.png)

**WinRVW.** El compresor de RVW OS sigue la organización de WinRAR: lista de archivos, barra con Añadir, Extraer en, Comprobar, Ver, Eliminar, Buscar e Información, y los mismos comandos en el botón derecho de Orbit.

- Abre `.rar`, `.zip`, `.7z`, `.tar`, `.gz`, `.bz2`, `.xz`, `.iso`, `.cab` y otros.
- Crea `.7z`, `.zip`, `.tar`, `.gz` y `.xz`, con contraseña, división en partes y archivos autoextraíbles.
- No crea `.rar`: la licencia de ese formato solo se lo permite a WinRAR. Si lo necesita, instale WinRAR desde rarlab.com.

![WinRVW](../assets/winrvw.png)

## Terminal

El Terminal se abre en PowerShell 7 y entiende las dos formas de escribir:

| Quiero | Windows | Linux |
|---|---|---|
| Limpiar la pantalla | `cls` | `clear` |
| Ver los archivos | `dir` | `ls -la` |
| Leer un archivo | `type nota.txt` | `cat nota.txt` |
| Buscar un texto | `findstr error log.txt` | `grep -i error log.txt` |

- **Pestañas:** `Ctrl+Shift+T` abre otra y `Ctrl+Shift+W` la cierra. La flecha junto al `+` permite elegir entre PowerShell, Símbolo del sistema y Linux.
- **Administrador:** haga clic derecho en el icono y elija **Ejecutar como administrador**.
- **Aspecto y atajos:** abra **Configuración** en el menú de la flecha.

La pestaña **Linux** es un shell ligero (BusyBox) con más de cien comandos sobre sus propios archivos. Para un Linux completo, con `apt`, vea la parte siguiente.

`winget` también funciona, en el Terminal y en el Símbolo del sistema: `winget search vlc`, `winget install VideoLAN.VLC`, `winget upgrade --all`. Es otro nombre de `lntget`, el gestor de paquetes del sistema, que usa el mismo catálogo.

![Terminal](../assets/terminal.png)

## Linux y Docker

```powershell
wsl --install            # instala Ubuntu; pide un usuario y una contraseña
wsl                      # abre Linux en la carpeta actual
wsl ls -la               # ejecuta un comando y vuelve
wsl --install docker     # instala Docker
docker run --rm --network host hello-world
```

Linux y Docker se descargan en ese momento: hace falta internet. Los programas de Linux se ejecutan dentro del propio RVW OS, sin máquina virtual. `wsl --shutdown` lo detiene todo.

Lo que ya funciona en Docker: `run`, `build`, `exec`, `logs`, `ps` y `stop`, con imágenes Linux de 64 bits.

Lo que todavía no funciona:

- redes propias y `-p`: use siempre `--network host`; el puerto del programa queda abierto en el equipo;
- límites de memoria y de procesador;
- Docker Desktop, que depende de la virtualización de Windows;
- las imágenes ocupan más espacio que en Linux, porque las capas se copian.

![Docker en el Terminal](../assets/linux.png)

## Cuenta de Google

Es opcional. En el primer uso elija **Iniciar sesión con Google**, o abra **Configuración → Cuentas → Cuenta de Google** cuando quiera. La página de Google se abre en Firefox; elija la cuenta y vuelva a RVW OS.

- Su nombre y su foto aparecen en el menú Inicio y en Configuración.
- La ventana de la cuenta ofrece Google Drive (vea abajo), Antigravity y KDE Connect, que comparte notificaciones, archivos y texto copiado con el teléfono Android.
- La cuenta del equipo sigue siendo local: se entra incluso sin internet.
- RVW OS pide solo nombre, correo y foto, no ve la contraseña y no guarda ninguna clave de acceso. **Desconectar** borra lo que quedó en el equipo.

![Cuenta local o Google](../assets/google.png)

### Google Drive en Orbit Explorer

RVW OS instala el **programa oficial de Google Drive**, descargado de Google en la primera conexión a internet. Está en el menú Inicio.

1. Abra **Google Drive** desde el menú, o desde la ventana de la cuenta.
2. Haga clic en **Empezar** y en **Iniciar sesión**. Firefox abre la página de Google; si su cuenta ya está abierta en él, basta con elegirla.
3. Drive aparece como un disco en Orbit Explorer, normalmente `G:`, y vuelve solo cada vez que inicia sesión en el equipo.

- El programa se actualiza solo, a través de Google.
- La cuenta de RVW OS y la de Google Drive son inicios de sesión separados: por seguridad, un programa no recibe la sesión de otro.
- Trae WebView2, una pieza de Microsoft que dibuja sus ventanas. No es un navegador: Firefox sigue siendo el único.
- Para quitarlo, use **Configuración → Aplicaciones**.

![Google Drive](../assets/drive.png)

## Antivirus

El antivirus viene instalado y activado; no hay nada que configurar. En la primera conexión a internet descarga las firmas solo, lo que tarda unos minutos. Después:

- actualiza sus firmas cada 6 horas;
- cambia su propio motor cuando Cisco publica una versión nueva, tras comprobar la firma y probar la detección;
- analiza los archivos nuevos en **Descargas** y en el **Escritorio**;
- analiza las memorias USB y tarjetas cuando se conectan;
- analiza un programa que vino de internet o de una memoria USB **antes de abrirlo**, y pregunta si confía en él cuando no tiene firma digital;
- avisa cuando un programa finge ser un documento, como `factura.pdf.exe`;
- analiza su carpeta de usuario una vez por semana, en segundo plano;
- aísla las amenazas en la cuarentena y avisa en pantalla.

El **escudo junto al reloj** muestra el estado: con una marca, protegido; vacío, descargando las firmas; con un aviso, desactivado. Haga clic en él para abrir el antivirus.

Para analizar algo al momento, haga clic derecho en el archivo, la carpeta o el disco y elija **Buscar virus**. O abra **Antivirus** en el menú Inicio:

- **Analizar:** análisis rápido, sus archivos o todo el equipo. O marque usted mismo carpetas, discos y programas instalados y haga clic en **Analizar lo marcado**.
- **Cuarentena:** lo que se aisló. Puede borrarlo o devolverlo a su lugar.
- **Historial:** lo que se analizó y se encontró.
- **Configuración:** active o desactive cada protección, elija entre aislar solo o preguntar antes, cuándo se hace el análisis programado y qué ignorar.

![Antivirus](../assets/antivirus.png)

![Elegir qué analizar](../assets/antivirus-scan.png)

**Si se aísla un archivo bueno:** abra **Cuarentena** y haga clic en **Devolver**. Vuelve a su lugar y deja de analizarse.

**Lo que no hace:** el motor es [ClamAV](https://www.clamav.net), libre y mantenido por Cisco. Reconoce amenazas conocidas. No vigila lo que hace un programa después de abrirse ni filtra sitios, como algunos antivirus de pago. Siga desconfiando de adjuntos y enlaces.

## Actualizar

**Configuración → Actualización de RVW OS → Comprobar.** El sistema lee `lntupdate.json` de la última [versión](https://github.com/rvwierzba/RVW-OS/releases), descarga el paquete, comprueba el SHA-256 y lo instala conservando sus archivos y programas.

**Programas:** una vez al día el sistema busca versiones nuevas en el sitio de cada fabricante y las instala en segundo plano. Se desactiva en la misma pantalla.

Las actualizaciones de Microsoft no sirven aquí: reemplazan archivos de Windows, y el código de RVW OS es otro. Las correcciones de seguridad vienen de LiberNT, la base del sistema.

## Resolver problemas

| Problema | Qué hacer |
|---|---|
| No arranca desde el USB | Desactive Secure Boot en el firmware y grabe de nuevo en modo *GPT/UEFI* |
| Pantalla lenta | Sin controlador de vídeo, el procesador lo dibuja todo. Instale el controlador en **Administrador de dispositivos** |
| Un programa no se abre | [Abra una issue](https://github.com/rvwierzba/RVW-OS/issues/new) con nombre, versión y el mensaje de error |
| El sistema se bloqueó o reinició | Adjunte `C:\lastboot.log` y `C:\prevboot.log` a la issue |

## Compilar

En Linux o WSL2 (Ubuntu 24.04), con 40 GB libres:

```bash
git clone https://github.com/rvwierzba/RVW-OS.git
cd RVW-OS

curl -fsSL https://raw.githubusercontent.com/LiberNT/libernt-build-toolchain/main/rosbe-unix-bootstrap.sh | sh
sudo apt-get install cmake ninja-build flex bison python3-mako python3-yaml python3-packaging glslang-tools msitools qemu-system-x86 ovmf
. ~/.local/opt/rosbe/rosbe-env.sh

scripts/feeds update mesa
./configure.sh --clang --release -a amd64 --no-feeds-update -DREACTOS_TARGET_NT=0xA00 -DBOOTLOADER_WIM_RAMDISK=ON
ninja -C output-Clang-amd64-release liberntiso
```

El resultado es `output-Clang-amd64-release/LiberNT.iso`, sin los programas. Para la ISO completa:

```bash
python3 scripts/rvw/bundle.py --out paquetes
cmake -DBUNDLED_PACKAGES=$PWD/paquetes output-Clang-amd64-release
ninja -C output-Clang-amd64-release rvwiso     # RVW-OS.iso
```

El inicio de sesión de Google solo se incluye si indica el archivo JSON del cliente OAuth: `-DGOOGLE_CLIENT_FILE=/ruta/cliente.json`. Ese archivo no va al repositorio.

 Los nombres internos de objetivos, DLL y carpetas siguen siendo los de LiberNT: cambiarlos rompería la compatibilidad y la sincronización de correcciones.

Para desarrollar, use Debug y compile solo el módulo modificado:

```bash
./configure.sh --clang -a amd64 --no-feeds-update
ninja -C output-Clang-amd64-debug explorer     # un módulo
ninja -C output-Clang-amd64-debug liberntimg   # disco ya instalado, para probar
```

## Dónde está cada parte

| Quiero cambiar | Archivos | Cómo aplicarlo |
|---|---|---|
| Logo, pantallas de arranque, fondos | `media/graphics/branding/rvw` | Cambie los SVG y ejecute `render.py` |
| Dock, bandeja, menú Inicio | `base/shell/explorer` | objetivo `explorer` |
| Anclaje automático en la Dock | `base/shell/explorer/autopin.cpp` | objetivo `explorer` |
| Tema: colores, botones, bordes | `media/themes/KDE/sources/rvw/rvwtheme.py` | Ejecute el script |
| Punteros | `media/cursors/rvwcursors.py` | Ejecute el script |
| Configuración | `base/applications/systemsettings` | objetivo `systemsettings` |
| Instalador y asistente | `base/setup/libernt` | objetivos `libernt` y `oobe` |
| Lista de programas predeterminados | `base/setup/libernt/oobeapps.inf` | archivo de texto |
| Terminal | `base/applications/terminal`; comandos de Linux en `submodules/busybox-payload.cmake` y `profile.ps1` | objetivo `terminal` |
| Linux y Docker | `subsystems/linux/lxcore`; comando `wsl` en `subsystems/linux/wsl` | objetivos `lxcore` y `wsl` |
| Antivirus | `base/applications/rvwguard`; versión del motor en `submodules/clamav-payload.cmake` | objetivo `rvwguard` |
| Explorador de archivos | versión de Orbit en `submodules/orbit-payload.cmake`; botones, tema, traducciones y carpetas del sistema (`places.cs`) en `base/applications/orbit` | `build.sh` de esa carpeta y objetivo `liberntiso` |
| Fotos | `base/applications/rvwphotos` | objetivo `rvwphotos` |
| WinRVW | `base/applications/winrvw`; versión del motor en `submodules/7zip-payload.cmake` | objetivo `winrvw` |
| Cuenta de Google y Drive | `base/applications/rvwaccount`; el programa de Drive en `base/setup/libernt/oobeapps.inf` | objetivo `rvwaccount` |
| Bienvenida | `base/applications/rvwwelcome` | objetivo `rvwwelcome` |
| Iconos de la bandeja | `media/graphics/tray-icons/render-tray-icons.py` | Ejecute el script |
| Servidor de actualización | `base/setup/libernt/lntupdate.inf` | archivo de texto |
| Traducciones | `lang/<idioma>.rc` de cada módulo | `python3 scripts/rvw/i18n_check.py` |
| La página del proyecto | `docs/template.html` y `docs/texts` | `python3 docs/build.py` |

### Idiomas

El inglés (`en-US`) es la referencia; el portugués (`pt-BR`) y el español (`es-ES`) lo acompañan siempre. Una cadena que falta aparece vacía en pantalla, así que todo texto nuevo entra en los tres archivos. `i18n_check.py` avisa de lo que falta y de `%s` o `%d` cambiados; `--all` incluye los módulos secundarios, aún parciales.

## Publicar una versión

1. Haga push o merge en `master`.
2. El workflow **Release** compila la ISO, suma 1 al número (1.0.0 → 1.0.1) y publica la versión. Los cambios solo de documentación no generan versión.
3. El botón de descarga y los equipos instalados pasan a usar la versión nueva.

**Google en la versión publicada:** en **Settings → Secrets and variables → Actions**, cree el secreto `RVW_GOOGLE_CLIENT` con el contenido del archivo JSON del cliente OAuth. Sin él, la versión sale sin ese inicio de sesión.

Para elegir el número: **Actions → Release → Run workflow**. Si la compilación falla, no se publica nada.

## Traer correcciones de LiberNT

Cada lunes el workflow **Upstream fixes** busca commits de seguridad en LiberNT y abre un pull request con los que se aplican sin conflicto y con las versiones nuevas de los programas de la ISO. Los conflictivos quedan listados en el texto. Para aceptar basta el merge: la versión nueva sale sola.

`python3 scripts/rvw/rebrand.py` vuelve a poner el nombre RVW OS en los textos que lleguen con el nombre antiguo.
