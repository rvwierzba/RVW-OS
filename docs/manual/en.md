<p align="center"><img src="../../media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="260"></p>

# RVW OS manual

[Português](pt.md) · **English** · [Español](es.md) · [Project page](https://rvwierzba.github.io/RVW-OS/en/)

- [Install](#install)
- [Use](#use)
- [Keyboard shortcuts](#keyboard-shortcuts)
- [Programs](#programs)
- [Terminal](#terminal)
- [Linux and Docker](#linux-and-docker)
- [Google account](#google-account)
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
| Internet | No | Yes, for updates |

<sub>\* A young project that keeps evolving. Back up before you install it on a disk with files of yours.</sub>

### Step by step

1. Download [RVW-OS.iso](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso). To check the file, compare the output of `certutil -hashfile RVW-OS.iso SHA256` with `RVW-OS.iso.sha256` from the same release.
2. Write it to a USB drive with [Rufus](https://rufus.ie), or attach the ISO as a DVD in a virtual machine.
3. Boot from it. The system runs straight from the ISO and leaves your disk alone, so you can try it first.
4. Open **Install RVW OS** on the desktop and choose the language and keyboard. Setup changes language at once.
5. Choose the disk or partition. Nothing is erased until you click **Install**.
6. Name the computer and create your account. A blank password signs in automatically.
7. Confirm that you have a backup, click **Install** and then **Restart**. Remove the USB drive.

![Setup](../assets/setup.png)

On first boot the [programs](#programs) install by themselves. The assistant asks only two things: whether you want to sign in with Google and whether you want the Google Antigravity app. To open it later, search for **Optional Components** in the Start menu.

Then the **welcome** screen shows up, only once. It says whether the antivirus is already protecting the computer and leads to the theme, the programs and the account. To see it again, press `Win+R` and type `rvwwelcome`.

![Welcome](../assets/welcome.png)

### Virtual machines

- **VirtualBox:** type *Windows 11 (64-bit)*, EFI on, 4 GB of memory, 32 GB SATA disk.
- **VMware:** *Windows 10 x64*, UEFI firmware, Secure Boot off.
- **Hyper-V:** Generation 2, Secure Boot off.
- **QEMU:** `qemu-system-x86_64 -machine q35 -accel kvm -cpu host -smp 4 -m 4096 -bios OVMF.fd -cdrom RVW-OS.iso -hda disk.qcow2`. Without acceleration (`-accel tcg`), use `-cpu max,-avx2,-avx,-fma,-f16c`: the AVX emulation of QEMU 8.2 crashes the window compositor.

## Use

- **Dock:** click an icon to open it; the dot below shows that it is running. Every installed program is pinned once. Right-click to unpin.
- **Theme:** **Settings → Personalization → Theme**. There are two, **Dark** and **Light**. The switch reaches windows, menus, title bars, the Dock and the RVW OS wallpaper; a picture of your own stays.
- **Wallpaper:** **Settings → Personalization → Background**. Six images are included.
- **Pointer:** **Settings → Accessibility → Mouse pointer style**. Black is the default; white and inverted are there too.
- **Language:** **Settings → Time & language → Language & region**. Sign out and back in to finish.
- **Shortcuts:** they are all in [Keyboard shortcuts](#keyboard-shortcuts).
- **Right-click a program:** **Run** and **Run as administrator**. On the desktop, in the Start menu, in Orbit Explorer and on the Dock.
- **Shut down:** Start menu, button in the lower corner: Shut down, Restart, Log off and Lock.
- **Desktop:** starts with the Recycle Bin, This PC and Control Panel only. Programs are in the Dock and in the Start menu.

![Settings](../assets/settings.png)

## Keyboard shortcuts

They work as in Windows.

| Keys | What they do |
| --- | --- |
| `Win` or `Ctrl+Esc` | Start menu |
| `Win+S`, `Win+Q` | Search programs and files |
| `Win+Shift+S`, `Print Screen` | Capture part of the screen: drag to choose the area, click a window or press `Enter` for the whole screen |
| `Win+Print Screen` | Capture the whole screen at once |
| `Win+V` | Clipboard history |
| `Win+Tab` | See all open windows |
| `Alt+Tab` | Switch windows |
| `Alt+F4` | Close the window; on the desktop, shut down |
| `Alt+Space` | Window menu |
| `Win+L` | Lock the computer |
| `Ctrl+Alt+Del` | Lock, sign out, change the password or open Task Manager |
| `Ctrl+Shift+Esc` | Task Manager |
| `Win+D`, `Win+M` | Show the desktop, minimize everything |
| `Win+Home` | Minimize every window but the current one |
| `Win+arrows` | Snap the window to a half or a quarter, maximize and minimize |
| `Win+Z` | Choose how to divide the screen: halves, thirds, quarters |
| `Win+Ctrl+T` | Keep the window always on top; again to let it go |
| `Win+.` | Emoji, straight into the text you are writing |
| `Win+Shift+C` | Pick the color of any point of the screen; its code is copied |
| `Win+1` to `Win+9` | Open the program in that position of the Dock |
| `Win+E`, `Win+R`, `Win+I` | Orbit Explorer, Run, Settings |
| `Win+A`, `Win+N` | Quick settings, notifications and calendar |
| `Win+X` | System tools |
| `Win+P`, `Win+U`, `Win++` | Display, Accessibility, Magnifier |
| `Win+Space` | Change the keyboard language |

Captures are copied and also saved in **Pictures → Screenshots**. The `Win+V` history keeps up to 25 items, in memory only: it is gone when you sign out, and passwords copied from a password manager are left out.

![All open windows](../assets/windows.png)

### Divide the screen

- **Drag the window to a side or a corner.** It takes that part, and the other windows show up in the free space for you to choose the one that goes there. `Esc` or a click outside dismisses them.
- **Drag to the top of the screen** and drop on one of the layouts that show up. They also come with `Win+Z` and when the pointer rests on the green maximize button.
- **Resize one and its neighbour follows:** drag the border between the two.
- **Shake the window** by its title bar to minimize the others; shake again to bring them back.

![Choosing the window for the other side](../assets/snap.png)

The **Registry Editor** opens with `Win+R` and `regedit`.

In a **virtual machine** the host may keep some of the keys. In VMware, use `Ctrl+Alt+Insert` instead of `Ctrl+Alt+Del`; `Win+L` locks the host.

## Programs

| Program | Default for | Source |
|---|---|---|
| Firefox | http, https, HTML and PDF | mozilla.org |
| OnlyOffice | Documents; saves as `.docx`, `.xlsx`, `.pptx` | github.com/ONLYOFFICE |
| Media Player Classic (MPC-HC) | Audio and video | github.com/clsid2/mpc-hc |
| Orbit Explorer | Folders and disks | github.com/danny19862025/orbit-file-manager |
| WhatsApp | Messages and calls | web.whatsapp.com, in the Firefox of the system |
| Logseq Note | Notes, journals and pages linked to each other | github.com/logseq/logseq |
| Photos | `.png`, `.jpg`, `.bmp`, `.gif`, `.tif`, `.ico` | Part of RVW OS |
| WinRVW | `.rar`, `.zip`, `.7z`, `.tar`, `.gz` | Part of RVW OS |
| Google Drive | Your Google files as a disk | dl.google.com |
| Antigravity CLI | Artificial intelligence in the Terminal, with the `agy` command | github.com/google-antigravity |
| Google Antigravity (optional) | Artificial intelligence; sign in with a Google account | antigravity.google |

The libraries that many programs ask for install by themselves too: Visual C++, .NET through Wine Mono, the FFmpeg codecs and PowerShell 7. Google Drive, Visual C++ and Wine Mono are downloaded from their publishers on the first internet connection; the rest comes in the ISO. Japanese typing installs only when the system language is Japanese. Each package is checked by digital signature or SHA-256 before it installs.

**Orbit Explorer.** It is the file explorer. It opens with `Win+E`, from its icon in the Dock, from **This PC**, from the Recycle Bin and from any folder. Each new folder opens in a tab of the same window. On computers with 3 GB of memory or more it is ready from the moment you sign in, so its window opens at once; closing the window only hides it. To turn this off, use **Settings → Apps → Startup**.

- `Space` shows a file without opening it, `Ctrl+T` opens a tab, `Ctrl+\` splits the window, `Ctrl+K` searches every disk and `Ctrl+H` shows the hidden items.
- The right-click menu has the antivirus, WinRVW and **More options of the system**, with the commands of the installed programs and, on a disk, **Format**.
- **View** switches between grid, details, columns and tree. The **Dropzone** keeps files from several folders to drop them all at once.
- The theme follows the system. Other themes and icon packs are behind the gear.
- It is updated together with RVW OS.

It is the only explorer of the system: This PC, the Control Panel, the network connections, the fonts, the printers, the administrative tools, ZIP files and the search (`Win+F`) open in it. Only the windows of the programs to open and save files are still those of the system.

![Orbit](../assets/orbit.png)

**Antigravity CLI.** Open the Terminal, go to the folder of your project and type `agy`. The first time, it opens Firefox for you to sign in with a Google account. `agy --help` lists the commands. The program is in `%LOCALAPPDATA%\agy\bin` and updates itself.

**Logseq Note.** It is Logseq with the name and the notepad icon of RVW OS, and the only text program of the system. Write in bullets, link a page to another with `[[name]]` and use the journal of the day. It updates itself. Its makers still call version 2 of Logseq a beta: export what matters from time to time.

Logseq keeps everything in its own pages and does not open loose files. So a double click on a `.txt`, `.ini` or `.log` opens a simple text window, with find and replace, zoom and printing. It keeps the encoding and the line endings of the file.

![Text window](../assets/note.png)

**WhatsApp.** It is WhatsApp Web in a window of its own, with a button on the Dock and no browser around it. To sign in, open WhatsApp on your phone, tap **Linked devices → Link a device** and point it at the code on the screen. The features are the ones that WhatsApp offers on the web to Firefox. The company distributes its Windows program only through the Microsoft Store, which RVW OS does not have; this one is neither made nor maintained by WhatsApp. The icon comes from the site itself, on the first connection to the internet.

**Photos.** Opens pictures with a double click. The arrows go through the folder, the mouse wheel zooms, `Ctrl+R` rotates, `Ctrl+E` edits in Paint, `Del` sends to the Recycle Bin, `F5` starts the slide show and `F11` uses the full screen.

![Photos](../assets/photos.png)

**WinRVW.** The archiver of RVW OS follows the layout of WinRAR: a file list, a tool bar with Add, Extract To, Test, View, Delete, Find and Info, and the same commands on the right-click menu of Orbit.

- It opens `.rar`, `.zip`, `.7z`, `.tar`, `.gz`, `.bz2`, `.xz`, `.iso`, `.cab` and others.
- It creates `.7z`, `.zip`, `.tar`, `.gz` and `.xz`, with passwords, split volumes and self-extracting archives.
- It does not create `.rar`: the licence of that format allows it only in WinRAR. If you need it, install WinRAR from rarlab.com.

![WinRVW](../assets/winrvw.png)

## Terminal

The Terminal opens in PowerShell 7 and understands both ways of writing:

| I want to | Windows | Linux |
|---|---|---|
| Clear the screen | `cls` | `clear` |
| See the files | `dir` | `ls -la` |
| Read a file | `type note.txt` | `cat note.txt` |
| Find a text | `findstr error log.txt` | `grep -i error log.txt` |

- **Tabs:** `Ctrl+Shift+T` opens another and `Ctrl+Shift+W` closes it. The arrow next to `+` chooses between PowerShell, Command Prompt and Linux.
- **Administrator:** right-click the icon and choose **Run as administrator**.
- **Look and shortcuts:** open **Settings** in the arrow menu.

The **Linux** tab is a light shell (BusyBox) with more than a hundred commands over your own files. For a complete Linux, with `apt`, see the next part.

`winget` works too, in the Terminal and in the Command Prompt: `winget search vlc`, `winget install VideoLAN.VLC`, `winget upgrade --all`. It is another name of `lntget`, the package manager of the system, which uses the same catalog.

![Terminal](../assets/terminal.png)

## Linux and Docker

```powershell
wsl --install            # installs Ubuntu; it asks for a user name and a password
wsl                      # opens Linux in the current folder
wsl ls -la               # runs one command and comes back
wsl --install docker     # installs Docker
docker run --rm --network host hello-world
```

Linux and Docker are downloaded at that moment, so you need the internet. Linux programs run inside RVW OS itself, without a virtual machine. `wsl --shutdown` stops everything.

What works in Docker: `run`, `build`, `exec`, `logs`, `ps` and `stop`, with 64-bit Linux images.

What does not work yet:

- separate networks and `-p`: always use `--network host`; the port of the program is open on the computer;
- memory and processor limits;
- Docker Desktop, which depends on the virtualization of Windows;
- images take more space than on Linux, because the layers are copied.

![Docker in the Terminal](../assets/linux.png)

## Google account

It is optional. Choose **Sign in with Google** on first use, or open **Settings → Accounts → Google account** whenever you like. The page of Google opens in Firefox; choose the account and come back to RVW OS.

- Your name and picture show in the Start menu and in Settings.
- The account window offers Google Drive (see below), Antigravity and KDE Connect, which shares notifications, files and copied text with an Android phone.
- The account of the computer stays local: you sign in even without the internet.
- RVW OS asks only for name, e-mail and picture, does not see the password and keeps no access key. **Disconnect** erases what was left on the computer.

![Local account or Google](../assets/google.png)

### Google Drive in Orbit Explorer

RVW OS installs the **official Google Drive program**, downloaded from Google on the first internet connection. It is in the Start menu.

1. Open **Google Drive** from the menu, or from the account window.
2. Click **Get started** and **Sign in**. Firefox opens the page of Google; if your account is already open there, just choose it.
3. Drive shows up as a disk in Orbit Explorer, usually `G:`, and comes back by itself every time you sign in to the computer.

- The program updates itself, through Google.
- The account of RVW OS and the one of Google Drive are separate sign-ins: for safety, one program does not receive the sign-in of another.
- It brings WebView2, a component of Microsoft that draws its windows. It is not a browser: Firefox is still the only one.
- To remove it, use **Settings → Apps**.

![Google Drive](../assets/drive.png)

## Antivirus

The antivirus comes installed and on; there is nothing to set up. On the first internet connection it downloads the signatures by itself, which takes a few minutes. After that it:

- updates its signatures every 6 hours;
- replaces its own engine when Cisco publishes a new version, after checking the signature and testing detection;
- checks new files in **Downloads** and on the **desktop**;
- checks USB drives and cards when they are plugged in;
- checks a program that came from the internet or from a USB drive **before it opens**, and asks whether you trust it when it has no digital signature;
- warns when a program pretends to be a document, such as `invoice.pdf.exe`;
- scans your user folder once a week in the background;
- isolates threats in the quarantine and tells you on screen.

The **shield next to the clock** shows the state: with a check mark, protected; empty, downloading the signatures; with a warning, turned off. Click it to open the antivirus.

To check something right away, right-click the file, folder or drive and choose **Scan for viruses**. Or open **Antivirus** in the Start menu:

- **Scan:** a quick scan, your files or the whole computer. Or tick folders, drives and installed programs yourself and click **Scan the ticked ones**.
- **Quarantine:** what was isolated. You can delete it or put it back where it was.
- **History:** what was scanned and found.
- **Settings:** turn each protection on or off, choose between isolating by itself and asking first, when the scheduled scan runs and what to skip.

![Antivirus](../assets/antivirus.png)

![Choose what to scan](../assets/antivirus-scan.png)

**If a good file is isolated:** open **Quarantine** and click **Restore**. It goes back to where it was and is no longer checked.

**What it does not do:** the engine is [ClamAV](https://www.clamav.net), free software maintained by Cisco. It recognises known threats. It does not watch what a program does after it opens or filter websites, as some paid antivirus programs do. Keep being careful with attachments and links.

## Update

**Settings → RVW OS Update → Check.** The system reads `lntupdate.json` from the latest [release](https://github.com/rvwierzba/RVW-OS/releases), downloads the package, checks its SHA-256 and installs it, keeping your files and programs.

**Programs:** once a day the system looks for newer versions on the site of each publisher and installs them in the background. The same screen turns that off.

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

The result is `output-Clang-amd64-release/LiberNT.iso`, without the programs. For the full ISO:

```bash
python3 scripts/rvw/bundle.py --out packages
cmake -DBUNDLED_PACKAGES=$PWD/packages output-Clang-amd64-release
ninja -C output-Clang-amd64-release rvwiso     # RVW-OS.iso
```

Google sign-in is built only with the JSON file of the OAuth client: `-DGOOGLE_CLIENT_FILE=/path/client.json`. That file does not go into the repository.

 Targets, DLLs and folders keep their LiberNT names inside: changing them would break compatibility and the sync of fixes.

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
| Terminal | `base/applications/terminal`; Linux commands in `submodules/busybox-payload.cmake` and `profile.ps1` | target `terminal` |
| Linux and Docker | `subsystems/linux/lxcore`; the `wsl` command in `subsystems/linux/wsl` | targets `lxcore` and `wsl` |
| Antivirus | `base/applications/rvwguard`; engine version in `submodules/clamav-payload.cmake` | target `rvwguard` |
| File explorer | version of Orbit in `submodules/orbit-payload.cmake`; buttons, theme, translations and folders of the system (`places.cs`) in `base/applications/orbit` | `build.sh` of that folder and target `liberntiso` |
| Photos | `base/applications/rvwphotos` | target `rvwphotos` |
| WinRVW | `base/applications/winrvw`; engine version in `submodules/7zip-payload.cmake` | target `winrvw` |
| Google account and Drive | `base/applications/rvwaccount`; the Drive program in `base/setup/libernt/oobeapps.inf` | target `rvwaccount` |
| Welcome | `base/applications/rvwwelcome` | target `rvwwelcome` |
| Tray icons | `media/graphics/tray-icons/render-tray-icons.py` | Run the script |
| Update server | `base/setup/libernt/lntupdate.inf` | text file |
| Translations | `lang/<language>.rc` of each module | `python3 scripts/rvw/i18n_check.py` |
| The project page | `docs/template.html` and `docs/texts` | `python3 docs/build.py` |

### Languages

English (`en-US`) is the reference; Portuguese (`pt-BR`) and Spanish (`es-ES`) always follow. A missing string shows up empty on screen, so every new text goes into the three files. `i18n_check.py` reports missing strings and swapped `%s` or `%d`; `--all` adds the secondary modules, which are still partial.

## Publish a version

1. Push or merge into `master`.
2. The **Release** workflow builds the ISO, adds 1 to the number (1.0.0 → 1.0.1) and publishes it. Documentation-only changes do not create a version.
3. The download button and installed computers move to the new version.

**Google sign-in in the published version:** in **Settings → Secrets and variables → Actions**, create the secret `RVW_GOOGLE_CLIENT` with the contents of the JSON file of the OAuth client. Without it the version comes without that sign-in.

To choose the number: **Actions → Release → Run workflow**. If the build fails, nothing is published.

## Bring in LiberNT fixes

Every Monday the **Upstream fixes** workflow looks for security commits in LiberNT and opens a pull request with those that apply cleanly and with newer versions of the programs in the ISO. Conflicting ones are listed in its text. Merging is all it takes: the new version follows.

`python3 scripts/rvw/rebrand.py` restores the RVW OS name in texts that arrive with the old one.
