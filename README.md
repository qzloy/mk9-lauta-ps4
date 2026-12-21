<div align="center">

<img src="docs/assets/logo.png" alt="MK9 by Lauta" width="420">

<h3>Mortal Kombat Komplete Edition, native on PC, with rollback netcode</h3>

<p>Made by <b>Lauta</b> · Non-profit.<br><sub>This fork adds a PS4 version you build yourself (<a href="#ps4">see below</a>).</sub></p>

<a href="https://github.com/machinebreak/mk9-lauta/releases/latest"><img width="330" src="https://img.shields.io/badge/Download-for%20Windows-B71C1C?style=for-the-badge&logo=github&logoColor=white" alt="Download for Windows"></a>
<a href="#ps4"><img width="330" src="https://img.shields.io/badge/Build-for%20PS4-003791?style=for-the-badge&logo=playstation&logoColor=white" alt="Build for PS4"></a>

<a href="https://discord.gg/7hbqkDmKHA"><img src="https://img.shields.io/badge/Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord"></a>
<a href="https://www.youtube.com/@LautaTWT?sub_confirmation=1"><img src="https://img.shields.io/badge/YouTube-FF0000?style=for-the-badge&logo=youtube&logoColor=white" alt="YouTube"></a>
<a href="https://www.instagram.com/lautatwt/"><img src="https://img.shields.io/badge/Instagram-E4405F?style=for-the-badge&logo=instagram&logoColor=white" alt="Instagram"></a>
<a href="https://kick.com/lautatech"><img src="https://img.shields.io/badge/Kick-53FC18?style=for-the-badge&logo=kick&logoColor=black" alt="Kick"></a>
<a href="https://whatsapp.com/channel/0029VbDpnc1545uwf4F6ju0Z"><img src="https://img.shields.io/badge/WhatsApp-25D366?style=for-the-badge&logo=whatsapp&logoColor=white" alt="WhatsApp channel"></a>
<a href="https://x.com/LautaTWT"><img src="https://img.shields.io/badge/X-000000?style=for-the-badge&logo=x&logoColor=white" alt="X (Twitter)"></a>

<p><b>Help keep the server running and the updates coming with a donation.</b></p>

<a href="#support-me"><img src="https://img.shields.io/badge/Support%20me-E53950?style=for-the-badge&logo=githubsponsors&logoColor=white" alt="Support me"></a>

<br>

<img src="https://img.shields.io/github/v/release/machinebreak/mk9-lauta?style=flat-square&label=version&color=B71C1C" alt="Version">
<img src="https://img.shields.io/github/downloads/machinebreak/mk9-lauta/total?style=flat-square&label=downloads&color=E67E22" alt="Downloads">
<img src="https://img.shields.io/badge/Windows-10%20%7C%2011-2D7DD2?style=flat-square" alt="Windows 10 and 11">
<img src="https://img.shields.io/badge/Linux-beta-FCC624?style=flat-square&logo=linux&logoColor=black" alt="Linux (beta)">
<img src="https://img.shields.io/badge/PS4-GoldHEN%20(fork)-003791?style=flat-square&logo=playstation&logoColor=white" alt="PS4 (GoldHEN, fork)">
<img src="https://img.shields.io/github/license/machinebreak/mk9-lauta?style=flat-square&label=license&color=555555" alt="GPL-3.0 license">

**English** · [Español](README.es.md)

<br>

<img src="docs/assets/pelea-online.jpg" alt="An online fight: Scorpion against Sub-Zero, with each player's name and flag under the health bars" width="100%">

</div>


## What is it?

**MK9 by Lauta** is the Xbox 360 release of Mortal Kombat Komplete Edition running natively on Windows (and on Linux,
in beta). It is not an emulator: the game's own code is recompiled for the PC, and on top of it comes what it needed to be played today:
online play with rollback, rooms to play with friends, graphics that adapt to your PC, and keyboard and controller
support ready for fighting.

> [!IMPORTANT]
> The game is not included. You need your own copy of **Mortal Kombat Komplete Edition for Xbox 360** as an `.iso`
> disc image (the European release: English, French, German, Spanish, Italian and Portuguese). The first time you open
> the program you pick your ISO, and that's it.

## Features

**Online with rollback.** Your moves come out at once and, when the connection hiccups, the game corrects itself
without stopping. Quick match, public rooms and private rooms with a code, chat, flags, a profile with your stats and
picture, and live spectating of other players' matches.

**The whole game.** Story mode, Ladder and Tag Ladder, two-player Versus on one PC, the Challenge Tower, Training, the
Krypt and every Komplete Edition fighter. Kratos, the PlayStation 3 release's guest fighter, downloads by himself the
first time you open the game, and the PS Vita release's extra costumes are there too (the MK2 and MK3 retro ones of
the ninjas, Mileena and Skarlet, and Kenshi's and Skarlet's alternate ones), each with its Babality: they are made in a
few seconds at the first start from your own game files (about 600 MB in `cache/costumes`; the game files are not
touched), nine of them with the PS Vita's own models and textures, from a separate pack of about 15 MB the game
downloads by itself ([mk9-lauta-vita-costumes](https://github.com/machinebreak/mk9-lauta-vita-costumes)), and
**F2 > Controls** turns them off. If you like, the character select shows the fighters in 3D (**F2 > Controls**): in
the costume you choose, in their stance, and when picked each one taunts its rival, looking at it, with one of its
Story lines (in the game's language) or its pre-fight intro. In
Practice each attack shows its frame data (startup and advantage on hit or on block),
and you can record the opponent with your controller and have it repeat what you did, once or in a loop (F5, F6 and
F7). In any fight your inputs can show on screen. Cutscenes can be skipped with START or A (the first time too), and if
you copy the PC version's `.bik` videos (for example an HQ videos mod) into the game's Movies folder, they play
instead.

**Runs on your PC.** Direct3D 12, Vulkan or Direct3D 11 (for old GPUs and drivers), from 480p to 4K. The first start picks a quality preset from your graphics
card ("Muy baja" to "Ultra"), and dynamic resolution lowers it a little when needed to keep 60 FPS. Integrated graphics
work too.

**Keyboard and controllers.** The keyboard comes set up for fighting, and Xbox, PlayStation and Switch Pro controllers
work with vibration and their own button prompts. Everything can be remapped.

**Updates by itself.** When a new version is out, the game says so at start and updates without touching your saves
or settings. With a `portable.txt` file next to mk9.exe, saves and achievements stay in the game's folder (portable
mode, as in Xenia).

## Installing

1. **Download** the `.zip` of the [latest release](https://github.com/machinebreak/mk9-lauta/releases/latest).
2. **Unpack it** anywhere with about 8 GB free (better not inside "Program Files").
3. **Open `mk9.exe`** and pick your game's `.iso` image, or the folder you already extracted it to. The installer checks
   the release and copies the files the game uses. This happens once; later starts go straight in.
4. **Play.** **F1** opens the online screens and **F2** the settings (with a controller: **BACK + Y** and
   **BACK + START**). The game starts in your PC's language (English, Spanish, Portuguese, French, German or
   Italian; any other is English), and so do the installer, F1 and F2 (in English, Spanish or Portuguese). The first
   start's steps and F2 change it.

> [!NOTE]
> The program has no digital signature, so Windows SmartScreen may say "Windows protected your PC": click **More info**
> and **Run anyway**. The first time you go online, Windows asks whether the game may use the network: **Allow** it.

## Requirements

| | What you need |
|---|---|
| **OS** | Windows 10 or 11, 64-bit |
| **Graphics** | Direct3D 12 (Shader Model 6) or Vulkan 1.2: NVIDIA GTX 600 or newer, AMD Radeon HD 7000 or newer, or Intel integrated from the 6th generation on (HD 520/530, UHD) or AMD Ryzen. Direct3D 11 (feature level 11_0) also runs it on older GPUs or old drivers (NVIDIA GTX 400, AMD HD 5000, Intel HD 2500/4000 and newer), though old integrated GPUs may be slow |
| **Memory** | 4 GB of RAM |
| **Disk** | About 8 GB free |
| **Game** | Your copy of Mortal Kombat Komplete Edition for Xbox 360, as an `.iso` (European release) |

## Linux (beta)

There is also a **native Linux build**, in beta: the same game, with the same online play (it plays against Windows
without trouble) and the same settings.

1. **Download** the `mk9-lauta-...-linux-x64.tar.gz` of the [latest release](https://github.com/machinebreak/mk9-lauta/releases/latest).
2. **Unpack it** anywhere with about 8 GB free and **open `mk9`** (double-click it, or `./mk9` in a terminal in its
   folder). To have it in the applications menu, run `crear-acceso-directo.sh` once.
3. The first start opens the installer, as on Windows: pick your `.iso` or the game's folder, or drop it on the window.

| | What you need |
|---|---|
| **OS** | 64-bit Linux with glibc 2.38 or newer: Ubuntu 24.04, Linux Mint 22, Fedora 39, Debian 13, Arch or SteamOS 3.6 and later (not Ubuntu 22.04 or Mint 21) |
| **Graphics** | Vulkan 1.2 and its driver: Mesa 23 or newer (AMD and Intel), or NVIDIA's driver 535 or newer |
| **Session** | X11, or Wayland with XWayland |

On the Steam Deck: in desktop mode, **Steam > Add a Non-Steam Game** and pick the `mk9` file.

> [!NOTE]
> It is a beta. If something does not work (graphics, controller, sound), tell us on [Discord](https://discord.gg/7hbqkDmKHA) with
> the newest `mk9_*.log` of the `logs` folder.

## Android (test beta)

There is also a **beta for Android phones**: the same game, with touch controls, Bluetooth controllers and the same
online (crossplay with Windows and Linux). It is a beta to learn which phones run it well: it has not been tested on
real phones yet.

1. **Download** the `.apk` of the [Android beta](https://github.com/machinebreak/mk9-lauta/releases/tag/v1.4.8-android.1)
   and open it (Android asks to allow installing apps from that source).
2. **Copy your `.iso`** to the phone and, when the game opens, tap **Choose the ISO...**: about 7 GB are copied once.

| | What you need |
|---|---|
| **System** | Android 10 or newer, 64-bit |
| **Graphics** | Vulkan 1.2 (most Snapdragon, Exynos, Dimensity and Helio G phones since 2019, with the system up to date) |
| **Space** | About 8 GB, plus the ISO while it installs |

How to report and what is known: [beta guide (Spanish)](docs/android/probadores.md).

## PS4

This fork adds a version for **PS4 with GoldHEN**: the same game, recompiled for the console, with the DualShock 4
and at 60 FPS (tested on a PS4 Pro on firmware 14.02 with GoldHEN). There is nothing to download: **you build it yourself**, from your own copy of the game,
on a PC with Linux or with WSL on Windows, and you give it your own pictures. That way nobody shares any game code.

> [!WARNING]
> **The PS4 port was vibecoded with [Claude](https://claude.ai).** The person who put it together is not a console
> developer: the code, fixes and guide were made with Claude Code and tested on a real PS4 Pro. Support is limited and
> there may be rough edges. If you know PS4 homebrew, ReXGlue, Vulkan/RADV or the Xenos GPU and want to lend a hand,
> issues and pull requests on [this fork](https://github.com/qzloy/mk9-lauta-ps4) are very welcome. Please don't ask
> Lauta or Lauta's Discord for help with the PS4 version: it is not part of Lauta's project.

**What works:** almost everything that was tested: the game's menus (Options and the pause menu included), Story,
fights and match after match, at a steady 60 FPS. **Not on PS4:** online play and the PC-only extras (the F1 and F2
windows, the first-run installer and the updater). In the first fight after starting the game, the
picture can glitch for a few seconds while shaders are compiled; later fights look right.

| | What you need |
|---|---|
| **Console** | A PS4 or PS4 Pro on a firmware GoldHEN supports, with GoldHEN and its FTP server running (tested: PS4 Pro, 14.02) |
| **PC** | 64-bit Linux, or Windows 10/11 with WSL 2 (tested on Ubuntu 24.04); 16 GB of RAM or more and about 60 GB free |
| **Game** | Your copy of Mortal Kombat Komplete Edition for Xbox 360, as an `.iso` (European version) |
| **Time** | Building the game takes hours on a modest PC (only once) |

### How to build it

**0. Windows only: WSL.** In PowerShell, `wsl --install -d Ubuntu-24.04`, restart and open "Ubuntu". Everything below
goes in that terminal. Work in your Linux home (`~`), not in `/mnt/c`: it is much faster.

**1. The packages and this repository:**

```bash
sudo apt install -y git curl xz-utils cmake ninja-build python3 python3-pil xdelta3 clang
git clone -b ps4 https://github.com/qzloy/mk9-lauta-ps4 ~/mk9-lauta-ps4
cd ~/mk9-lauta-ps4
tools/linux/check_deps.sh       # if anything is missing, it prints the apt command to install it
```

**2. The PS4 tools** (OpenOrbis, SMW's PS4 SDK, LLVM 21; downloaded and checked into `~/ps4tc` for you):

```bash
tools/ps4/setup-toolchain.sh
. ~/ps4tc/env.sh                # in every new terminal you build from
```

**3. Your disc:** extract your `.iso` into `assets/game_root` (from WSL, your C: drive is `/mnt/c`):

```bash
python3 tools/extract_iso.py "/mnt/c/Users/<you>/Downloads/MK9.iso" -o assets/game_root
```

**4. Translate the game's code** from your `default.xex` (it goes to `app/generated`: it's yours, don't share it):

```bash
cmake -S sdk -B out/host -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-21 -DCMAKE_CXX_COMPILER=clang++-21 -DCMAKE_C_FLAGS=-march=x86-64-v2 -DCMAKE_CXX_FLAGS=-march=x86-64-v2
cmake --build out/host --target rexglue
tools/codegen.sh
```

**5. The eboot** (the long part; with less than 16 GB of RAM add `-j2` to `ninja`):

```bash
cmake -S app -B out/ps4 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/tools/ps4/cmake/ps4-mk9.cmake -DREXGLUE_ENABLE_TRACY=OFF -DREXSDK_DIR=$PWD/sdk -DSA2_GLSLANG_VALIDATOR=$PS4_GLSLANG
ninja -C out/ps4 mk9_eboot
```

**6. Your pictures.** The repository ships no artwork: you choose the icon and the background. Put an `icon.png` (or
`.jpg`; square, 512×512 or larger) for the icon and a `splash.jpg` (or `.png`; 16:9, 1920×1080 or larger) for the
start screen and the PS4 menu's background in `~/mk9-pictures`. Crop out the age rating and store logos and it looks
like a real console icon. Without pictures, the package gets a plain text icon.

```bash
mkdir -p ~/mk9-pictures
cp "/mnt/c/Users/<you>/Pictures/my-icon.png" ~/mk9-pictures/icon.png
cp "/mnt/c/Users/<you>/Pictures/my-wallpaper.jpg" ~/mk9-pictures/splash.jpg
```

**7. The `.pkg`**, and a copy on your Windows desktop:

```bash
PS4_VERSION=01.00 tools/ps4/make-pkg.sh out/ps4/mk9_eboot/eboot.bin
cp out/ps4-pkg/MK9-Lauta-PS4_v01.00.pkg "/mnt/c/Users/<you>/Desktop/"
```

**8. On the console:**

1. Install the `.pkg` with GoldHEN's **Package Installer** (from a USB drive or over the network).
2. With an FTP client (FileZilla, for example; GoldHEN listens on port 2121), copy **everything in**
   `assets/game_root` to `/data/mk9-lauta/game_root/` on the console, with `default.xex` and without the
   `$SystemUpdate` folder. From Windows, the folder is `\\wsl.localhost\Ubuntu-24.04\home\<you>\mk9-lauta-ps4\assets\game_root`.
3. Start **Mortal Kombat Komplete Edition (mk9-lauta)**. The first start takes longer: it compiles shaders.

If something goes wrong, the logs are in `/data/mk9-lauta` (start with `boot-trace.log` and `crash.log`). The full
guide, with the logs, diagnostics and how to update the eboot with small patches, is in
[docs/ps4/README.md](docs/ps4/README.md).

> [!CAUTION]
> The eboot, the `.pkg` and `app/generated` hold code translated from **your** copy of the game: they are for your
> own console only. Don't upload or share them. Share this repository, not what you built.

## Playing online

1. Press **F1** and choose your name.
2. Use **Quick match**, create a room (public, or private with a code to share with a friend) or join one with its
   code.
3. When both players press **I'm ready**, the game restarts already connected. One player picks **VERSUS** (one vs
   one, two vs two or test your luck), the other joins with START, and each picks a fighter.
4. Four of you, two at each PC? Before "I'm ready" tick **Two of us at this PC**, and in the main menu press RB until
   **4 PLAYERS**: each one picks a team and a fighter.
5. Four of you, each at their own PC? Create a **2 vs 2 room** (or use **Quick match 2 vs 2**): when everyone is ready
   the host presses **Start the fight**, and in the game it is the same, RB until **4 PLAYERS**.
6. Three or four taking turns? Create a **King of the Hill** room: two fight and the others watch live; the winner
   stays and the loser goes to the end of the line.

Both players need the same version (and the PS Vita costumes both on or both off); the game updates itself. Online matches always start with the default buttons
(so both PCs play exactly the same); choose your own for online fights in **F2 > Controls > Online buttons**.
The full players' guide (in Spanish) is in [docs/online/guia-jugadores.md](docs/online/guia-jugadores.md) and in the
zip's `LEEME.txt`.

## Community

Join the [Discord](https://discord.gg/7hbqkDmKHA) to find opponents, get the news first and get help. Bugs can also go
to the [issues](https://github.com/machinebreak/mk9-lauta/issues), with the latest `mk9_*.log` from the `logs` folder.

**PS4 matters go to this fork:** open an [issue here](https://github.com/qzloy/mk9-lauta-ps4/issues) with your
`boot-trace.log` and `crash.log`, not on Lauta's Discord or issues.

## Support me

MK9 by Lauta is free, has no ads, and I make it in my spare time. If you enjoy it, a donation helps keep the online
server running (the rooms, quick match and the connections between players) and the updates coming.

<p align="center">
<a href="https://ko-fi.com/lautatwt"><img src="https://img.shields.io/badge/Ko--fi-Donate-FF6433?style=for-the-badge&logo=kofi&logoColor=white" alt="Donate on Ko-fi"></a>
</p>

- **[Ko-fi](https://ko-fi.com/lautatwt)**: from any country.

Donations are voluntary and unlock nothing: the game is and will stay free for everyone. In the game, all of this is in
**F2 > Apóyame** (or the main menu's **Support** button).

**Thank you, Irrit8!** Their donation brought the opponent's recording in Practice, now there for everyone.

**Can't donate?** No problem: following me on all my networks and sharing the project helps a lot too:
[YouTube](https://www.youtube.com/@LautaTWT?sub_confirmation=1) · [Instagram](https://www.instagram.com/lautatwt/) ·
[Kick](https://kick.com/lautatech) · [X](https://x.com/LautaTWT) ·
[WhatsApp channel](https://whatsapp.com/channel/0029VbDpnc1545uwf4F6ju0Z) · [Discord](https://discord.gg/7hbqkDmKHA).

## Building from source

You need Visual Studio 2022 Build Tools, LLVM clang 20, Python 3, Git and about 30 GB free; see
[docs/building.md](docs/building.md). The build extracts your disc, translates the game's code from your `default.xex`
(into `app/generated`, which is not in this repository) and builds the program. `tools/release/make_release.ps1 -Zip`
packs a release (the program, the Visual C++ runtime, the guide and the licenses; no game data). The PS4 version is
built on Linux or WSL with the steps in [PS4](#ps4); the technical details are in [docs/ps4/README.md](docs/ps4/README.md).

## Credits

**MK9 by Lauta** is a project by **Lauta** ([machinebreak](https://github.com/machinebreak) on GitHub), built on the
work of many people who share their code:

- [mk9-nx](https://github.com/Thorhax/mk9-nx), [Thorhax](https://github.com/Thorhax)'s static recompilation of MK9, and
  the projects it comes from.
- The [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) by Tom Clay, with parts of [Xenia](https://xenia.jp).
- [reNut](https://github.com/masterspike52/reNut) by masterspike52, the renderer, used with its author's permission.
- [plume](https://github.com/renderbag/plume), [XenosRecomp](https://github.com/hedge-dev/XenosRecomp),
  [libjuice](https://github.com/paullouisageneau/libjuice), [SDL](https://www.libsdl.org), [FFmpeg](https://ffmpeg.org)
  and [Dear ImGui](https://github.com/ocornut/imgui).
- [eLGatoRDV](https://github.com/eLGatoRDV/mk9-kratos-xbox360)'s Xbox 360 port of Kratos.
- For the PS4 version: [SMW](https://github.com/iHaiDeeZ/SMW) (the PS4 tools, runtime and SDK),
  [Crema](https://github.com/iHaiDeeZ/Crema) (Mesa's RADV on the PS4), [OpenOrbis](https://github.com/OpenOrbis),
  [PacBrew](https://github.com/PacBrew) and [GoldHEN](https://github.com/GoldHEN/GoldHEN); and the PS4 ports
  [skate3-ps4](https://github.com/OnlyMoisties/skate3-ps4) by OnlyMoisties and
  [gta4-ps4](https://github.com/plastikman/gta4-ps4) by plastikman, whose fixes this port follows.

The full list, with every license, is in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License and legal

This project's code is free software under the [GPL-3.0](LICENSE); the SDK (`sdk/`) is under BSD-3-Clause
([sdk/LICENSE](sdk/LICENSE)) and the shader translator (`shaders/`) under MIT ([shaders/LICENSE.md](shaders/LICENSE.md)).
Whoever passes it on, changed or not, has to offer its source under the same license. The game's code, translated
from your disc when the program is built, is not ours: it belongs to the game's rights holders. That is why the PS4
eboot and `.pkg` are never distributed: everyone builds their own.

This is a free, non-profit fan project. It is not affiliated with or endorsed by Warner Bros. Games, NetherRealm
Studios, Microsoft or any other rights holder of the game. Mortal Kombat is a trademark of Warner Bros. Entertainment.
It includes no game files: you need your own legally obtained copy.

<div align="center">
<br>
<img src="docs/assets/logo.png" alt="MK9 by Lauta" width="150">
<br>
<sub>Made by Lauta, for the community.</sub>
</div>
