<p align="center">
  <img src="media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="420">
</p>

<p align="center">
  <b>Light, good-looking, free of bloatware and able to run Windows programs.</b><br>
  A free operating system in English, Portuguese and Spanish, based on <a href="https://github.com/LiberNT/LiberNT">LiberNT</a> (NT 10.0).
</p>

<p align="center">
  <a href="https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso"><img src="https://img.shields.io/badge/Download_the_ISO-64_bit-1fbf8f?style=for-the-badge&labelColor=1f55e6" alt="Download the RVW OS ISO" height="44"></a>
</p>

<p align="center">
  <a href="https://rvwierzba.github.io/RVW-OS/en/">Project page</a> ·
  <a href="docs/manual/en.md">Manual</a> ·
  <a href="https://github.com/rvwierzba/RVW-OS/releases">All versions</a> ·
  <a href="https://github.com/rvwierzba/RVW-OS/issues/new">Report a problem</a>
</p>

<div align="center">

[Português](README.md) · **English** · [Español](README.es.md)

</div>

![RVW OS desktop](docs/assets/desktop.png)

<table>
  <tr>
    <td><img src="docs/assets/start.png" alt="Start menu"></td>
    <td><img src="docs/assets/settings.png" alt="Settings"></td>
  </tr>
  <tr>
    <td align="center">Start menu</td>
    <td align="center">Settings</td>
  </tr>
  <tr>
    <td><img src="docs/assets/terminal.png" alt="Terminal with tabs"></td>
    <td><img src="docs/assets/light.png" alt="Light theme"></td>
  </tr>
  <tr>
    <td align="center">Terminal with tabs</td>
    <td align="center">Light theme</td>
  </tr>
  <tr>
    <td><img src="docs/assets/antivirus.png" alt="Antivirus"></td>
    <td><img src="docs/assets/setup-desktop.png" alt="Setup"></td>
  </tr>
  <tr>
    <td align="center">Antivirus</td>
    <td align="center">Setup</td>
  </tr>
</table>

## What it has

- A central, translucent **Dock**. Every installed program appears there by itself.
- **Dark by default**, with a light theme in **Settings → Personalization**.
- **Round window buttons** on the right, a black pointer with a soft glow and a blue waiting ring.
- **Three languages** on the main screens and in Setup: English, Portuguese and Spanish.
- **Antivirus already on:** the free ClamAV engine with an interface of our own. It checks what arrives in Downloads and on the desktop by itself and isolates threats.
- **No bloatware:** no ads, telemetry, OneDrive or program you cannot clear.
- **Compatible** with 64-bit and 32-bit `.exe` and `.msi` installers, through the NT 10.0 architecture.

### Default programs

The first-boot assistant downloads each one from its official site, checks its signature or SHA-256 and makes it the default. It needs internet access.

| Program | Opens |
|---|---|
| **Firefox** (the only browser) | Pages, links and PDF |
| **OnlyOffice** | Documents, spreadsheets and slides; saves as `.docx`, `.xlsx` and `.pptx` |
| **Media Player Classic (MPC-HC)** | Audio and video; it is the player of the K-Lite Codec Pack |
| **7-Zip** | `.rar`, `.7z`, `.tar`, `.gz` and others |
| **Google Antigravity** | Artificial intelligence to create and code; sign in with your Google account |

## Install

1. [Download the ISO](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso).
2. Write it to a USB drive with [Rufus](https://rufus.ie), or open the ISO in a virtual machine (UEFI, 4 GB of memory, 32 GB disk).
3. Boot from it, open **Install RVW OS**, choose your language and follow Setup.

> [!WARNING]
> RVW OS is experimental. Try it in a virtual machine first, and do not install it on a computer whose data has no backup.

Requirements, virtual machines and troubleshooting are in the [manual](docs/manual/en.md).

## Updates and security

- **They come from this repository.** The system reads the latest [release](https://github.com/rvwierzba/RVW-OS/releases), checks its SHA-256 and installs it in **Settings → RVW OS Update**.
- **Every change on `master` becomes a version** automatically. If the build fails, nothing is published.
- **LiberNT security fixes** arrive every Monday in a pull request and leave the RVW OS parts alone.
- **Microsoft updates do not apply:** they replace files of Windows, and this is different code.

## Develop

```bash
. ~/.local/opt/rosbe/rosbe-env.sh
scripts/feeds update mesa
./configure.sh --clang --release -a amd64 --no-feeds-update -DREACTOS_TARGET_NT=0xA00 -DBOOTLOADER_WIM_RAMDISK=ON
ninja -C output-Clang-amd64-release liberntiso
```

| Document | What for |
|---|---|
| [Manual](docs/manual/en.md) | Install, use, build and publish |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Send changes |
| [AGENTS.md](AGENTS.md) | Engineering rules, for people and coding agents |
| [CODING_STYLE.md](CODING_STYLE.md) | Code style |
| [Visual identity](media/graphics/branding/rvw/README.md) | Logo, colours and wallpapers |

## Credits and licence

RVW OS is based on [LiberNT](https://github.com/LiberNT/LiberNT) and [ReactOS](https://reactos.org) and keeps their licences ([COPYING](COPYING), [CREDITS.md](CREDITS.md)). The LiberNT name and logo belong to the LiberNT project, so RVW OS uses [its own name and artwork](TRADEMARK.md). Firefox, OnlyOffice, MPC-HC, 7-Zip, ClamAV and Antigravity belong to their authors. Not affiliated with Microsoft.
