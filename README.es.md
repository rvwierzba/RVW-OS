<p align="center">
  <img src="media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="420">
</p>

<p align="center">
  <b>Ligero, bonito, sin bloatware y compatible con programas de Windows.</b><br>
  Sistema operativo libre en español, portugués e inglés, basado en <a href="https://github.com/LiberNT/LiberNT">LiberNT</a> (NT 10.0).
</p>

<p align="center">
  <a href="https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso"><img src="https://img.shields.io/badge/Descargar_la_ISO-1f55e6?style=for-the-badge" alt="Descargar la ISO de RVW OS" height="44"></a><br>
  <sub>64 bits, gratis y de código abierto</sub>
</p>

<p align="center">
  <a href="https://rvwierzba.github.io/RVW-OS/es/">Página del proyecto</a> ·
  <a href="docs/manual/es.md">Manual</a> ·
  <a href="https://github.com/rvwierzba/RVW-OS/releases">Todas las versiones</a> ·
  <a href="https://github.com/rvwierzba/RVW-OS/issues/new">Informar de un problema</a>
</p>

<div align="center">

[Português](README.md) · [English](README.en.md) · **Español**

</div>

![Escritorio de RVW OS](docs/assets/desktop.png)

<table>
  <tr>
    <td><img src="docs/assets/start.png" alt="Menú Inicio"></td>
    <td><img src="docs/assets/settings.png" alt="Configuración"></td>
  </tr>
  <tr>
    <td align="center">Menú Inicio</td>
    <td align="center">Configuración</td>
  </tr>
  <tr>
    <td><img src="docs/assets/terminal.png" alt="Terminal: comandos de Windows y de Linux"></td>
    <td><img src="docs/assets/light.png" alt="Tema claro"></td>
  </tr>
  <tr>
    <td align="center">Terminal: comandos de Windows y de Linux</td>
    <td align="center">Tema claro</td>
  </tr>
  <tr>
    <td><img src="docs/assets/antivirus.png" alt="Antivirus"></td>
    <td><img src="docs/assets/setup-desktop.png" alt="Instalador"></td>
  </tr>
  <tr>
    <td align="center">Antivirus</td>
    <td align="center">Instalador</td>
  </tr>
  <tr>
    <td><img src="docs/assets/winrvw.png" alt="WinRVW"></td>
    <td><img src="docs/assets/google.png" alt="Entrar con Google, si quiere"></td>
  </tr>
  <tr>
    <td align="center">WinRVW</td>
    <td align="center">Entrar con Google, si quiere</td>
  </tr>
  <tr>
    <td><img src="docs/assets/welcome.png" alt="Bienvenida con el estado del antivirus"></td>
    <td><img src="docs/assets/drive.png" alt="Google Drive oficial, ya instalado"></td>
  </tr>
  <tr>
    <td align="center">Bienvenida con el estado del antivirus</td>
    <td align="center">Google Drive oficial, ya instalado</td>
  </tr>
</table>

## Qué tiene

- **Dock** central y translúcida. Todo programa instalado aparece en ella solo.
- **Dos temas, Dark y Light:** el oscuro es el predeterminado, y el cambio en **Configuración → Personalización** alcanza a ventanas, menús, Dock y fondo de pantalla a la vez.
- **Botones de ventana redondos** a la derecha, puntero negro con brillo y anillo de espera azul.
- **Tres idiomas** en las pantallas principales y en el instalador: español, portugués e inglés.
- **Antivirus ya activado:** interfaz propia sobre el motor libre ClamAV. Analiza solo las descargas, el Escritorio y las memorias USB, revisa los programas de internet antes de abrirlos y aísla amenazas. También puede elegir qué analizar: carpetas, discos o programas.
- **Bienvenida en el primer uso:** una pantalla muestra que el antivirus está trabajando y lleva al tema, a los programas y a la cuenta.
- **Los atajos que ya conoce:** `Win+Shift+S` captura la pantalla, `Win+V` abre el historial del portapapeles, `Win+Tab` muestra las ventanas y `Win+L` bloquea. La lista completa está en el [manual](docs/manual/es.md#atajos-de-teclado).
- **Divida la pantalla sin esfuerzo:** arrastre una ventana a un lado y elija la otra. `Win+Z` muestra las divisiones listas, el borde entre dos ventanas mueve las dos y `Win+.` abre los emojis.
- **Sin bloatware:** nada de publicidad, telemetría, OneDrive ni programas que no pueda quitar.
- **La cuenta a su manera:** una en este equipo, sin internet, o su cuenta de Google, si quiere. El **programa oficial de Google Drive** ya viene instalado y muestra sus archivos como un disco.
- **Un solo Terminal para todo:** `cls` y `clear`, `dir` y `ls -la` funcionan en la misma ventana, con pestañas y opción de administrador.
- **Linux y Docker cuando los necesite:** `wsl --install` instala Ubuntu y `wsl --install docker` instala Docker.
- **Compatible** con instaladores `.exe` y `.msi` de 64 y 32 bits, por la arquitectura NT 10.0.

### Programas predeterminados

Vienen en la ISO y se instalan solos en el idioma del sistema, sin preguntas y sin internet. Solo Google Drive se descarga de Google, en la primera conexión.

| Programa | Abre |
|---|---|
| **Firefox** (único navegador) | Páginas, enlaces y PDF |
| **OnlyOffice** | Documentos, hojas de cálculo y presentaciones; guarda en `.docx`, `.xlsx` y `.pptx` |
| **Media Player Classic (MPC-HC)** | Audio y vídeo; es el reproductor del K-Lite Codec Pack |
| **Orbit Explorer** | Carpetas, discos, Este equipo, Panel de control y Papelera: es el único explorador del sistema, con pestañas, ventana dividida, búsqueda en todo y vista previa con la barra espaciadora |
| **WhatsApp** | Mensajes: es WhatsApp Web en una ventana propia, con botón en el Dock |
| **Logseq Note** | Notas, diarios y páginas enlazadas; es Logseq con icono de bloc de notas. Los archivos `.txt` se abren en una ventana de texto sencilla |
| **Fotos** | `.png`, `.jpg`, `.bmp`, `.gif`, `.tif` e `.ico`; programa propio de RVW OS, con zoom, rotación, presentación y edición en Paint |
| **WinRVW** | `.rar`, `.zip`, `.7z`, `.tar`, `.gz` y otros; programa propio de RVW OS, con contraseña, división en partes y archivos autoextraíbles |
| **Google Drive** | Sus archivos de Google como un disco en Orbit Explorer; programa oficial, que se actualiza solo |
| **Antigravity CLI** | La inteligencia artificial de Google en el Terminal: escriba `agy` y entre con su cuenta |

La única pregunta es si quiere también la aplicación **Google Antigravity**, la inteligencia artificial de Google para crear y programar.

### Cuenta de Google (opcional)

En el primer uso elige entre **usar una cuenta en este equipo** o **entrar con Google**. Con Google, su nombre y su foto aparecen en el sistema, y RVW OS ofrece Google Drive, Antigravity y KDE Connect, que conecta el equipo con su teléfono Android. La sesión se inicia en la página de Google, en Firefox: RVW OS no ve su contraseña y pide solo nombre, correo y foto. Google Drive tiene su propio inicio de sesión, también en Firefox: si su cuenta ya está abierta, basta con elegirla.

## Instalar

1. [Descargue la ISO](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso).
2. Grábela en un USB con [Rufus](https://rufus.ie), o abra la ISO en una máquina virtual (UEFI, 4 GB de memoria, 32 GB de disco).
3. Arranque desde ella, abra **Install RVW OS**, elija el idioma y siga el instalador.

<sub>\* Proyecto nuevo, en evolución. Haga una copia de seguridad antes de instalarlo en un disco con archivos suyos.</sub>

Los requisitos, las máquinas virtuales y la solución de problemas están en el [manual](docs/manual/es.md).

## Actualizaciones y seguridad

- **Salen de este repositorio.** El sistema consulta la última [versión](https://github.com/rvwierzba/RVW-OS/releases), comprueba el SHA-256 y la instala en **Configuración → Actualización de RVW OS**.
- **Cada cambio en `master` se convierte en versión** automáticamente. Si la compilación falla, no se publica nada.
- **Los programas se actualizan solos**, una vez al día, desde el sitio de cada fabricante. Se puede desactivar en la misma pantalla.
- **El antivirus** renueva sus firmas cada 6 horas y su propio motor cuando Cisco publica una versión nueva.
- **Las correcciones de seguridad de LiberNT** y las versiones nuevas de los programas de la ISO llegan cada lunes en un pull request, sin tocar lo propio de RVW OS.
- **Las actualizaciones de Microsoft no sirven:** reemplazan archivos de Windows, y este código es otro.

## Desarrollar

```bash
. ~/.local/opt/rosbe/rosbe-env.sh
scripts/feeds update mesa
./configure.sh --clang --release -a amd64 --no-feeds-update -DREACTOS_TARGET_NT=0xA00 -DBOOTLOADER_WIM_RAMDISK=ON
ninja -C output-Clang-amd64-release liberntiso
```

| Documento | Para qué |
|---|---|
| [Manual](docs/manual/es.md) | Instalar, usar, compilar y publicar |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Enviar cambios |
| [AGENTS.md](AGENTS.md) | Reglas de ingeniería, para personas y agentes de código |
| [CODING_STYLE.md](CODING_STYLE.md) | Estilo de código |
| [Identidad visual](media/graphics/branding/rvw/README.md) | Logo, colores y fondos |

## Créditos y licencia

RVW OS se basa en [LiberNT](https://github.com/LiberNT/LiberNT) y [ReactOS](https://reactos.org) y mantiene sus licencias ([COPYING](COPYING), [CREDITS.md](CREDITS.md)). El nombre y el logotipo LiberNT pertenecen al proyecto LiberNT; por eso RVW OS usa [nombre y arte propios](TRADEMARK.md). Firefox, OnlyOffice, MPC-HC, ClamAV y Antigravity pertenecen a sus autores. WinRVW usa el motor libre de [7-Zip](https://www.7-zip.org), de Igor Pavlov. Sin vínculo con Microsoft.
