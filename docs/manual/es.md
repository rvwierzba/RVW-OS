<p align="center"><img src="../../media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="260"></p>

# Manual de RVW OS

[Português](pt.md) · [English](en.md) · **Español** · [Página del proyecto](https://rvwierzba.github.io/RVW-OS/es/)

- [Instalar](#instalar)
- [Usar](#usar)
- [Programas](#programas)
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
| Internet | No | Sí, para descargar los programas predeterminados |

> [!WARNING]
> El sistema es experimental. Haga una copia de seguridad y empiece por una máquina virtual. Nunca lo instale en un disco con datos que no pueda perder.

### Paso a paso

1. Descargue [RVW-OS.iso](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso). Para comprobar el archivo, compare el resultado de `certutil -hashfile RVW-OS.iso SHA256` con `RVW-OS.iso.sha256`, publicado en la misma versión.
2. Grábela en un USB con [Rufus](https://rufus.ie), o monte la ISO como DVD en la máquina virtual.
3. Arranque desde ella. El sistema se abre directamente de la ISO, sin tocar su disco, para que lo pruebe.
4. Abra **Install RVW OS** en el escritorio y elija el idioma y el teclado. El instalador cambia de idioma al momento.
5. Elija el disco o la partición. No se borra nada hasta que haga clic en **Instalar**.
6. Dé un nombre al equipo y cree la cuenta. Con la contraseña en blanco, el sistema entra solo.
7. Confirme que hizo la copia de seguridad, haga clic en **Instalar** y, al final, en **Reiniciar**. Retire el USB.

![Instalador](../assets/setup.png)

En el primer arranque, un asistente ofrece los [programas predeterminados](#programas). Para abrirlo después, busque **Componentes opcionales** en el menú Inicio.

### Máquina virtual

- **VirtualBox:** tipo *Windows 11 (64-bit)*, EFI activado, 4 GB de memoria, disco SATA de 32 GB.
- **VMware:** *Windows 10 x64*, firmware UEFI, Secure Boot desactivado.
- **Hyper-V:** Generación 2, Secure Boot desactivado.
- **QEMU:** `qemu-system-x86_64 -machine q35 -accel kvm -cpu host -smp 4 -m 4096 -bios OVMF.fd -cdrom RVW-OS.iso -hda disco.qcow2`. Sin aceleración (`-accel tcg`), use `-cpu max,-avx2,-avx,-fma,-f16c`: la emulación de AVX de QEMU 8.2 hace fallar el compositor de ventanas.

## Usar

- **Dock:** haga clic en un icono para abrirlo; el punto de abajo indica que el programa está abierto. Todo programa instalado se ancla una vez. Clic derecho para desanclar.
- **Tema claro u oscuro:** **Configuración → Personalización → Modo del tema**. El cambio afecta a ventanas, menús y barras de título.
- **Fondo de pantalla:** **Configuración → Personalización → Fondo**. Incluye seis imágenes.
- **Puntero:** **Configuración → Accesibilidad → Estilo del puntero del ratón**. El predeterminado es el negro; también hay blanco e invertido.
- **Idioma:** **Configuración → Hora e idioma → Idioma y región**. Cierre la sesión y vuelva a entrar para terminar.
- **Atajos:** `Win` abre Inicio, `Win+R` ejecuta, `Win+E` abre el Explorador, `Win+I` abre Configuración.

![Configuración](../assets/settings.png)

## Programas

| Programa | Predeterminado para | Origen |
|---|---|---|
| Firefox | http, https, HTML y PDF | mozilla.org |
| OnlyOffice | Documentos; guarda en `.docx`, `.xlsx`, `.pptx` | github.com/ONLYOFFICE |
| Media Player Classic (MPC-HC) | Audio y vídeo | github.com/clsid2/mpc-hc |
| 7-Zip | `.rar`, `.7z`, `.tar`, `.gz` | github.com/ip7z |
| Google Antigravity | Inteligencia artificial; entre con su cuenta de Google | antigravity.google |

El asistente también ofrece bibliotecas que piden muchos programas: Visual C++, .NET mediante Wine Mono, códecs de FFmpeg y PowerShell 7. Cada paquete se comprueba por firma digital o SHA-256 antes de instalarse.

**Terminal.** Windows Terminal de Microsoft no se abre en RVW OS porque depende de Windows.UI.Xaml, que solo existe en Windows. El Terminal del sistema tiene los mismos colores, fuente y pestañas.

**WinRAR.** 7-Zip ocupa su lugar por ser libre; abre `.rar`. Si prefiere WinRAR, descárguelo de rarlab.com e instálelo normalmente.

## Antivirus

El antivirus viene instalado y activado; no hay nada que configurar. En la primera conexión a internet descarga las firmas solo, lo que tarda unos minutos. Después:

- actualiza las firmas cada 6 horas;
- analiza los archivos nuevos en **Descargas** y en el **Escritorio**;
- analiza su carpeta de usuario una vez por semana, en segundo plano;
- aísla las amenazas en la cuarentena y avisa en pantalla.

Para analizar algo al momento, haga clic derecho en el archivo, la carpeta o el disco y elija **Buscar virus**. Las opciones están en **Antivirus**, en el menú Inicio.

![Antivirus](../assets/antivirus.png)

**Si se aísla un archivo bueno:** abra la cuarentena, quite el final `.0.quarantine` del nombre y mueva el archivo de vuelta. `log.txt` dice de dónde vino.

**Lo que no hace:** el motor es [ClamAV](https://www.clamav.net), libre y mantenido por Cisco. Reconoce amenazas conocidas, pero no bloquea un programa en el instante en que se abre ni filtra sitios, como algunos antivirus de pago. Siga desconfiando de adjuntos y enlaces.

## Actualizar

**Configuración → Actualización de RVW OS → Comprobar.** El sistema lee `lntupdate.json` de la última [versión](https://github.com/rvwierzba/RVW-OS/releases), descarga el paquete, comprueba el SHA-256 y lo instala conservando sus archivos y programas.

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

El resultado es `output-Clang-amd64-release/LiberNT.iso`. Los nombres internos de objetivos, DLL y carpetas siguen siendo los de LiberNT: cambiarlos rompería la compatibilidad y la sincronización de correcciones.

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
| Terminal | `base/applications/terminal` | objetivo `terminal` |
| Antivirus | `base/applications/rvwguard`; versión del motor en `submodules/clamav-payload.cmake` | objetivo `rvwguard` |
| Servidor de actualización | `base/setup/libernt/lntupdate.inf` | archivo de texto |
| Traducciones | `lang/<idioma>.rc` de cada módulo | `python3 scripts/rvw/i18n_check.py` |
| La página del proyecto | `docs/template.html` y `docs/texts` | `python3 docs/build.py` |

### Idiomas

El inglés (`en-US`) es la referencia; el portugués (`pt-BR`) y el español (`es-ES`) lo acompañan siempre. Una cadena que falta aparece vacía en pantalla, así que todo texto nuevo entra en los tres archivos. `i18n_check.py` avisa de lo que falta y de `%s` o `%d` cambiados; `--all` incluye los módulos secundarios, aún parciales.

## Publicar una versión

1. Haga push o merge en `master`.
2. El workflow **Release** compila la ISO, suma 1 al número (1.0.0 → 1.0.1) y publica la versión. Los cambios solo de documentación no generan versión.
3. El botón de descarga y los equipos instalados pasan a usar la versión nueva.

Para elegir el número: **Actions → Release → Run workflow**. Si la compilación falla, no se publica nada.

## Traer correcciones de LiberNT

Cada lunes el workflow **Upstream fixes** busca commits de seguridad en LiberNT y abre un pull request con los que se aplican sin conflicto. Los conflictivos quedan listados en el texto. Para aceptar basta el merge: la versión nueva sale sola.

`python3 scripts/rvw/rebrand.py` vuelve a poner el nombre RVW OS en los textos que lleguen con el nombre antiguo.
