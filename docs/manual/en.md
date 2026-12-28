<p align="center"><img src="../../media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="260"></p>

# RVW OS manual

[Português](pt.md) · **English** · [Español](es.md) · [Project page](https://rvwierzba.github.io/RVW-OS/en/)

- [Install](#install)
- [Use](#use)
- [Programs](#programs)
- [Antivirus](#antivirus)
- [Update](#update)
- [Fix problems](#fix-problems)
- [Build](#build)
- [Where each part lives](#where-each-part-lives)
- [Publish a version](#publish-a-version)
- [Bring in LiberNT fixes](#bring-in-libernt-fixes)

## Install

### What you need

| | Minimum | Recommended |
|---|---|---|
| Processor | 64-bit (amd64) | 4 cores |
| Memory | 3 GB | 4 GB or more |
| Disk | 20 GB | 32 GB or more |
| Firmware | UEFI or BIOS | UEFI with Secure Boot off |
| Internet | No | Yes, to download the default programs |

> [!WARNING]
> The system is experimental. Back up and start with a virtual machine. Never install it on a disk with data you cannot lose.

### Step by step

1. Download [RVW-OS.iso](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso). To check the file, compare the output of `certutil -hashfile RVW-OS.iso SHA256` with `RVW-OS.iso.sha256` from the same release.
2. Write it to a USB drive with [Rufus](https://rufus.ie), or attach the ISO as a DVD in a virtual machine.
3. Boot from it. The system runs straight from the ISO and leaves your disk alone, so you can try it first.
4. Open **Install RVW OS** on the desktop and choose the language and keyboard. Setup changes language at once.
5. Choose the disk or partition. Nothing is erased until you click **Install**.
6. Name the computer and create your account. A blank password signs in automatically.
7. Confirm that you have a backup, click **Install** and then **Restart**. Remove the USB drive.

![Setup](../assets/setup.png)

On first boot an assistant offers the [default programs](#programs). To open it later, search for **Optional Components** in the Start menu.

### Virtual machines

- **VirtualBox:** type *Windows 11 (64-bit)*, EFI on, 4 GB of memory, 32 GB SATA disk.
- **VMware:** *Windows 10 x64*, UEFI firmware, Secure Boot off.
- **Hyper-V:** Generation 2, Secure Boot off.
- **QEMU:** `qemu-system-x86_64 -machine q35 -accel kvm -cpu host -smp 4 -m 4096 -bios OVMF.fd -cdrom RVW-OS.iso -hda disk.qcow2`. Without acceleration (`-accel tcg`), use `-cpu max,-avx2,-avx,-fma,-f16c`: the AVX emulation of QEMU 8.2 crashes the window compositor.

## Use

- **Dock:** click an icon to open it; the dot below shows that it is running. Every installed program is pinned once. Right-click to unpin.
- **Light or dark:** **Settings → Personalization → Theme mode**. The switch reaches windows, menus and title bars.
- **Wallpaper:** **Settings → Personalization → Background**. Six images are included.
- **Pointer:** **Settings → Accessibility → Mouse pointer style**. Black is the default; white and inverted are there too.
- **Language:** **Settings → Time & language → Language & region**. Sign out and back in to finish.
- **Shortcuts:** `Win` opens Start, `Win+R` runs a command, `Win+E` opens File Explorer, `Win+I` opens Settings.

![Settings](../assets/settings.png)

## Programs

| Program | Default for | Source |
|---|---|---|
| Firefox | http, https, HTML and PDF | mozilla.org |
| OnlyOffice | Documents; saves as `.docx`, `.xlsx`, `.pptx` | github.com/ONLYOFFICE |
| Media Player Classic (MPC-HC) | Audio and video | github.com/clsid2/mpc-hc |
| 7-Zip | `.rar`, `.7z`, `.tar`, `.gz` | github.com/ip7z |
| Google Antigravity | Artificial intelligence; sign in with a Google account | antigravity.google |

The assistant also offers libraries that many programs ask for: Visual C++, .NET through Wine Mono, the FFmpeg codecs and PowerShell 7. Each package is checked by digital signature or SHA-256 before it installs.

**Terminal.** Microsoft's Windows Terminal does not start on RVW OS because it needs Windows.UI.Xaml, which exists only in Windows. The system Terminal has the same colours, font and tabs.

**WinRAR.** 7-Zip takes its place because it is free software; it opens `.rar`. If you prefer WinRAR, download it from rarlab.com and install it as usual.

## Antivirus

The antivirus comes installed and on; there is nothing to set up. On the first internet connection it downloads the signatures by itself, which takes a few minutes. After that it:

- updates the signatures every 6 hours;
- checks new files in **Downloads** and on the **desktop**;
- scans your user folder once a week in the background;
- isolates threats in the quarantine and tells you on screen.

To check something right away, right-click the file, folder or drive and choose **Scan for viruses**. The options are in **Antivirus**, in the Start menu.

![Antivirus](../assets/antivirus.png)

**If a good file is isolated:** open the quarantine, remove the `.0.quarantine` ending from its name and move it back. `log.txt` says where it came from.

**What it does not do:** the engine is [ClamAV](https://www.clamav.net), free software maintained by Cisco. It recognises known threats, but it does not block a program at the moment it opens or filter websites, as some paid antivirus programs do. Keep being careful with attachments and links.

## Update

**Settings → RVW OS Update → Check.** The system reads `lntupdate.json` from the latest [release](https://github.com/rvwierzba/RVW-OS/releases), downloads the package, checks its SHA-256 and installs it, keeping your files and programs.

Microsoft updates cannot be used: they replace files of Windows, and RVW OS is different code. Security fixes come from LiberNT, the base of the system.

## Fix problems

| Problem | What to do |
|---|---|
| The USB drive does not boot | Turn Secure Boot off in the firmware and write the drive again in *GPT/UEFI* mode |
| The screen is slow | Without a graphics driver the processor draws everything. Install the driver in **Device Manager** |
| A program does not open | [Open an issue](https://github.com/rvwierzba/RVW-OS/issues/new) with its name, version and error message |
| The system froze or restarted | Attach `C:\lastboot.log` and `C:\prevboot.log` to the issue |

## Build

On Linux or WSL2 (Ubuntu 24.04) with 40 GB free:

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

The result is `output-Clang-amd64-release/LiberNT.iso`. Targets, DLLs and folders keep their LiberNT names inside: changing them would break compatibility and the sync of fixes.

To develop, use Debug and build only the module you changed:

```bash
./configure.sh --clang -a amd64 --no-feeds-update
ninja -C output-Clang-amd64-debug explorer     # one module
ninja -C output-Clang-amd64-debug liberntimg   # preinstalled disk, to test
```

## Where each part lives

| I want to change | Files | How to apply |
|---|---|---|
| Logo, boot screens, wallpapers | `media/graphics/branding/rvw` | Replace the SVGs and run `render.py` |
| Dock, tray, Start menu | `base/shell/explorer` | target `explorer` |
| Automatic pinning | `base/shell/explorer/autopin.cpp` | target `explorer` |
| Theme: colours, buttons, borders | `media/themes/KDE/sources/rvw/rvwtheme.py` | Run the script |
| Pointers | `media/cursors/rvwcursors.py` | Run the script |
| Settings | `base/applications/systemsettings` | target `systemsettings` |
| Setup and assistant | `base/setup/libernt` | targets `libernt` and `oobe` |
| Default program list | `base/setup/libernt/oobeapps.inf` | text file |
| Terminal | `base/applications/terminal` | target `terminal` |
| Antivirus | `base/applications/rvwguard`; engine version in `submodules/clamav-payload.cmake` | target `rvwguard` |
| Update server | `base/setup/libernt/lntupdate.inf` | text file |
| Translations | `lang/<language>.rc` of each module | `python3 scripts/rvw/i18n_check.py` |
| The project page | `docs/template.html` and `docs/texts` | `python3 docs/build.py` |

### Languages

English (`en-US`) is the reference; Portuguese (`pt-BR`) and Spanish (`es-ES`) always follow. A missing string shows up empty on screen, so every new text goes into the three files. `i18n_check.py` reports missing strings and swapped `%s` or `%d`; `--all` adds the secondary modules, which are still partial.

## Publish a version

1. Push or merge into `master`.
2. The **Release** workflow builds the ISO, adds 1 to the number (1.0.0 → 1.0.1) and publishes it. Documentation-only changes do not create a version.
3. The download button and installed computers move to the new version.

To choose the number: **Actions → Release → Run workflow**. If the build fails, nothing is published.

## Bring in LiberNT fixes

Every Monday the **Upstream fixes** workflow looks for security commits in LiberNT and opens a pull request with those that apply cleanly. Conflicting ones are listed in its text. Merging is all it takes: the new version follows.

`python3 scripts/rvw/rebrand.py` restores the RVW OS name in texts that arrive with the old one.
