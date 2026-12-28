<p align="center">
  <img src="media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="420">
</p>

<p align="center">
  <b>Ligero, bonito, sin bloatware y compatible con programas de Windows.</b><br>
  Sistema operativo libre en español, portugués e inglés, basado en <a href="https://github.com/LiberNT/LiberNT">LiberNT</a> (NT 10.0).
</p>

<p align="center">
  <a href="https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso"><img src="https://img.shields.io/badge/Descargar_la_ISO-64_bits-1fbf8f?style=for-the-badge&labelColor=1f55e6" alt="Descargar la ISO de RVW OS" height="44"></a>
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
    <td><img src="docs/assets/terminal.png" alt="Terminal con pestañas"></td>
    <td><img src="docs/assets/light.png" alt="Tema claro"></td>
  </tr>
  <tr>
    <td align="center">Terminal con pestañas</td>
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
</table>

## Qué tiene

- **Dock** central y translúcida. Todo programa instalado aparece en ella solo.
- **Tema oscuro por defecto**, con tema claro en **Configuración → Personalización**.
- **Botones de ventana redondos** a la derecha, puntero negro con brillo y anillo de espera azul.
- **Tres idiomas** en las pantallas principales y en el instalador: español, portugués e inglés.
- **Antivirus ya activado:** el motor libre ClamAV con interfaz propia. Analiza solo lo que llega a Descargas y al Escritorio y aísla las amenazas.
- **Sin bloatware:** nada de publicidad, telemetría, OneDrive ni programas que no pueda desmarcar.
- **Compatible** con instaladores `.exe` y `.msi` de 64 y 32 bits, por la arquitectura NT 10.0.

### Programas predeterminados

El asistente del primer arranque descarga cada uno de su sitio oficial, comprueba la firma o el SHA-256 y lo deja como predeterminado. Necesita internet.

| Programa | Abre |
|---|---|
| **Firefox** (único navegador) | Páginas, enlaces y PDF |
| **OnlyOffice** | Documentos, hojas de cálculo y presentaciones; guarda en `.docx`, `.xlsx` y `.pptx` |
| **Media Player Classic (MPC-HC)** | Audio y vídeo; es el reproductor del K-Lite Codec Pack |
| **7-Zip** | `.rar`, `.7z`, `.tar`, `.gz` y otros |
| **Google Antigravity** | Inteligencia artificial para crear y programar; entre con su cuenta de Google |

## Instalar

1. [Descargue la ISO](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso).
2. Grábela en un USB con [Rufus](https://rufus.ie), o abra la ISO en una máquina virtual (UEFI, 4 GB de memoria, 32 GB de disco).
3. Arranque desde ella, abra **Install RVW OS**, elija el idioma y siga el instalador.

> [!WARNING]
> RVW OS es experimental. Pruébelo primero en una máquina virtual y no lo instale en un equipo con datos sin copia de seguridad.

Los requisitos, las máquinas virtuales y la solución de problemas están en el [manual](docs/manual/es.md).

## Actualizaciones y seguridad

- **Salen de este repositorio.** El sistema consulta la última [versión](https://github.com/rvwierzba/RVW-OS/releases), comprueba el SHA-256 y la instala en **Configuración → Actualización de RVW OS**.
- **Cada cambio en `master` se convierte en versión** automáticamente. Si la compilación falla, no se publica nada.
- **Las correcciones de seguridad de LiberNT** llegan cada lunes en un pull request, sin tocar lo propio de RVW OS.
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

RVW OS se basa en [LiberNT](https://github.com/LiberNT/LiberNT) y [ReactOS](https://reactos.org) y mantiene sus licencias ([COPYING](COPYING), [CREDITS.md](CREDITS.md)). El nombre y el logotipo LiberNT pertenecen al proyecto LiberNT; por eso RVW OS usa [nombre y arte propios](TRADEMARK.md). Firefox, OnlyOffice, MPC-HC, 7-Zip, ClamAV y Antigravity pertenecen a sus autores. Sin vínculo con Microsoft.
