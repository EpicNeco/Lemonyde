<div align="center">
  
<img width="200" height="200" alt="lemonyde-logo" src="/assets/lemonyde.svg" />

# 🍹🍋 Lemonyde
![GitHub License](https://img.shields.io/github/license/epicneco/lemonyde?style=for-the-badge&logo=gnu&logoColor=%23A42E2B&labelColor=black&color=%23A42E2B)
![GitHub Release](https://img.shields.io/github/v/release/epicneco/lemonyde?style=for-the-badge&logo=git&label=latest&labelColor=black&color=%23F03C2E)
![GitHub Downloads (all assets, all releases)](https://img.shields.io/github/downloads/epicneco/lemonyde/total?style=for-the-badge&logo=GitHub&labelColor=black&color=gray)
![Platform](https://img.shields.io/badge/platform-linux-white?logo=linux&logoColor=000000&style=for-the-badge&color=f5bd20&labelColor=FDEFC7)
[![Discord](https://img.shields.io/discord/1541849281298829353?style=for-the-badge&logo=Discord&logoColor=white&label=discord&labelColor=%235865F2&color=black)](https://dc.gg/lemonyde)
</div>


An unofficial, community-made passion project **bootstrapper for [Mocktail](<https://mocktail.bigrat.space>)** application
that runs Roblox on Linux. Lemonyde gives Mocktail a native GTK4 +
libadwaita GUI for the stuff you'd otherwise do by hand in a terminal or
text editor: installing/updating/launching Sober, editing FastFlags
(FFlags), and tweaking its wrapper settings.




# Install

```
curl -fsSL https://raw.githubusercontent.com/EpicNeco/Lemonyde/main/install.sh | bash
```

this installs the app to `~/.local/bin` and updates it if needed


or alternatively you can try the [experemental aur/pacman packages](https://github.com/epicneco/lemonyde/releases/v0.13-alpha)
but they are pretty much useless lmao



## Features

- **One-click install / update / launch / uninstall** for mocktail,
  with a live streaming log so you can see exactly what Lemonyde is doing.
- **Multi-instance launch** — open several *isolated* Mocktail windows at once
  (e.g. to play on separate accounts side by side). 
  **Heads up:** Roblox's rules treat running multiple clients at the
  same time as against policy, and community reports say it can trigger an
  anti-cheat flag on your account — Lemonyde shows this warning in the app
  too, so use it at your own discretion. Note the FFlag/Settings editors
  only manage your *main* Mocktail install, not the isolated instance slots.
- **FFlag editor** — add, edit, and remove entries in the `fflags.json` with:
  - Three ready-made presets (Low-End/VRAM Fix, Balanced, Maximum Fidelity)
  - A library of flags **confirmed to be on Roblox's client-config allowlist**
    (flags outside the allowlist are silently ignored by Roblox, so Lemonyde
    doesn't bother listing unconfirmed ones)
- **Texture Overrides** dumps the textures
  

## Where things live

| What | Path |
|---|---|
| Config | `~/.config/mocktail/config.yaml` |
| Mocktail | `~/.config/mocktail/fflags.json` |
| Custom asset overlay | `~/.config/mocktail/textures` |
| Multi Instance Slots | `~/.local/share/lemonyde/instances` |

## FFlags: know the limits

Since September 2025, Roblox enforces a strict **allowlist** for locally
overridden FastFlags — anything not on that list is ignored, even if it's
spelled correctly. Lemonyde's flag library only includes flags confirmed
to still be active (rendering/LOD, MSAA, texture quality, grass distance,
etc.). Don't attempt to bypass the allowlist or use cache/memory-editing
tricks.

## License

**Do whatever you like with this bootstrapper as long as you make the changed version FOSS and public.**


**Not affiliated with Roblox Corporation or Mocktail/Nightcap Developers.**


keep in mind : **!!!LEMONYDE IS IN DEVELOPMENT SO EXPECT CHANGES AND BUGS!!!**
