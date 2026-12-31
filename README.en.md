<p align="center">
  <img src="media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="420">
</p>

<p align="center">
  <b>Light, good-looking, free of bloatware and able to run Windows programs.</b><br>
  A free operating system in English, Portuguese and Spanish, based on <a href="https://github.com/LiberNT/LiberNT">LiberNT</a> (NT 10.0).
</p>

<p align="center">
  <a href="https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso"><img src="https://img.shields.io/badge/Download_the_ISO-1f55e6?style=for-the-badge" alt="Download the RVW OS ISO" height="44"></a><br>
  <sub>64-bit, free and open source</sub>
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
    <td><img src="docs/assets/terminal.png" alt="Terminal: Windows and Linux commands"></td>
    <td><img src="docs/assets/light.png" alt="Light theme"></td>
  </tr>
  <tr>
    <td align="center">Terminal: Windows and Linux commands</td>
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
  <tr>
    <td><img src="docs/assets/winrvw.png" alt="WinRVW"></td>
    <td><img src="docs/assets/google.png" alt="Google sign-in, if you want it"></td>
  </tr>
  <tr>
    <td align="center">WinRVW</td>
    <td align="center">Google sign-in, if you want it</td>
  </tr>
  <tr>
    <td><img src="docs/assets/welcome.png" alt="Welcome with the state of the antivirus"></td>
    <td><img src="docs/assets/drive.png" alt="Official Google Drive, already installed"></td>
  </tr>
  <tr>
    <td align="center">Welcome with the state of the antivirus</td>
    <td align="center">Official Google Drive, already installed</td>
  </tr>
</table>

## What it has

- A central, translucent **Dock**. Every installed program appears there by itself.
- **Two themes, Dark and Light:** dark is the default, and the switch in **Settings → Personalization** changes windows, menus, the Dock and the wallpaper together.
- **Round window buttons** on the right, a black pointer with a soft glow and a blue waiting ring.
- **Three languages** on the main screens and in Setup: English, Portuguese and Spanish.
- **Antivirus already on:** our own interface over the free ClamAV engine. It checks downloads, the desktop and USB drives by itself, looks at programs from the internet before they open and isolates threats. You can also choose what to scan: folders, drives or programs.
- **A welcome on first use:** one screen shows that the antivirus is working and leads to the theme, the programs and the account.
- **The shortcuts you already know:** `Win+Shift+S` captures the screen, `Win+V` opens the clipboard history, `Win+Tab` shows the windows and `Win+L` locks. The full list is in the [manual](docs/manual/en.md#keyboard-shortcuts).
- **Divide the screen with no effort:** drag a window to a side and choose the other one. `Win+Z` shows the ready layouts, the border between two windows moves both and `Win+.` opens the emoji.
- **No bloatware:** no ads, telemetry, OneDrive or program you cannot remove.
- **An account your way:** one on this computer, with no internet, or your Google account, if you want. The **official Google Drive program** comes installed and shows your files as a disk.
- **One Terminal for everything:** `cls` and `clear`, `dir` and `ls -la` work in the same window, with tabs and an administrator option.
- **Linux and Docker when you need them:** `wsl --install` installs Ubuntu and `wsl --install docker` installs Docker.
- **Compatible** with 64-bit and 32-bit `.exe` and `.msi` installers, through the NT 10.0 architecture.

### Default programs

They come in the ISO and install by themselves in the language of the system, with no questions and no internet. Only Google Drive is downloaded from Google, on the first connection.

| Program | Opens |
|---|---|
| **Firefox** (the only browser) | Pages, links and PDF |
| **OnlyOffice** | Documents, spreadsheets and slides; saves as `.docx`, `.xlsx` and `.pptx` |
| **Media Player Classic (MPC-HC)** | Audio and video; it is the player of the K-Lite Codec Pack |
| **Orbit Explorer** | Folders, disks, This PC, Control Panel and Recycle Bin: it is the only explorer of the system, with tabs, split view, search everywhere and preview with the space bar |
| **WhatsApp** | Messages: it is WhatsApp Web in a window of its own, with a button on the Dock |
| **Logseq Note** | Notes, journals and linked pages; it is Logseq with a notepad for an icon. `.txt` files open in a simple text window |
| **Photos** | `.png`, `.jpg`, `.bmp`, `.gif`, `.tif` and `.ico`; a program of RVW OS itself, with zoom, rotation, slide show and editing in Paint |
| **WinRVW** | `.rar`, `.zip`, `.7z`, `.tar`, `.gz` and others; a program of RVW OS itself, with passwords, split volumes and self-extracting archives |
| **Google Drive** | Your Google files as a disk in Orbit Explorer; the official program, which updates itself |
| **Antigravity CLI** | The artificial intelligence of Google in the Terminal: type `agy` and sign in with your account |

The only question is whether you also want the **Google Antigravity** app, the artificial intelligence of Google to create and code.

### Google account (optional)

On first use you choose between **an account on this computer** and **signing in with Google**. With Google, your name and picture show in the system, and RVW OS offers Google Drive, Antigravity and KDE Connect, which links the computer to your Android phone. You sign in on the page of Google, in Firefox: RVW OS never sees your password and asks only for name, e-mail and picture. Google Drive has its own sign-in, also in Firefox: if your account is already open there, just choose it.

## Install

1. [Download the ISO](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso).
2. Write it to a USB drive with [Rufus](https://rufus.ie), or open the ISO in a virtual machine (UEFI, 4 GB of memory, 32 GB disk).
3. Boot from it, open **Install RVW OS**, choose your language and follow Setup.

<sub>\* A young project that keeps evolving. Back up before you install it on a disk with files of yours.</sub>

Requirements, virtual machines and troubleshooting are in the [manual](docs/manual/en.md).

## Updates and security

- **They come from this repository.** The system reads the latest [release](https://github.com/rvwierzba/RVW-OS/releases), checks its SHA-256 and installs it in **Settings → RVW OS Update**.
- **Every change on `master` becomes a version** automatically. If the build fails, nothing is published.
- **Programs update themselves** once a day from the site of each publisher. You can turn that off on the same screen.
- **The antivirus** renews its signatures every 6 hours, and its own engine when Cisco publishes a new version.
- **LiberNT security fixes** and newer versions of the programs in the ISO arrive every Monday in a pull request and leave the RVW OS parts alone.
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

RVW OS is based on [LiberNT](https://github.com/LiberNT/LiberNT) and [ReactOS](https://reactos.org) and keeps their licences ([COPYING](COPYING), [CREDITS.md](CREDITS.md)). The LiberNT name and logo belong to the LiberNT project, so RVW OS uses [its own name and artwork](TRADEMARK.md). Firefox, OnlyOffice, MPC-HC, ClamAV and Antigravity belong to their authors. WinRVW uses the free engine of [7-Zip](https://www.7-zip.org), by Igor Pavlov. Not affiliated with Microsoft.
