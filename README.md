# Ember Launcher

A personal Minecraft launcher for Windows, built on the open-source
[Prism Launcher](https://github.com/PrismLauncher/PrismLauncher) 12.0.0.

**This is a fork. It is not Prism Launcher and is not endorsed by or affiliated
with the Prism Launcher project.** Please don't send Prism Launcher's team bug
reports about this build.

## What's different from Prism Launcher

- Ember name and logo; Prism's news feed, updater, Discord, Matrix and Reddit links removed.
- Prism's Microsoft sign-in client ID and CurseForge API key are **not** included.
  Builds read your own from the repository secrets `MSA_CLIENT_ID` and
  `CURSEFORGE_API_KEY`, and you can also paste them into the launcher under
  Settings > APIs.
- Ships with ready-made profiles, each with performance mods already installed
  (all downloaded from Modrinth and checked by sha512 at build time):
  - **Ember 26.2 (Max)**, the default: Fabric, Sodium, Lithium, FerriteCore,
    ImmediatelyFast, Entity Culling, Mod Menu and the Ember HUD mod
    (`ember-hud-mod/`). Max-quality video settings tuned to keep FPS high.
  - **Ember 26.4**: the same performance mods for the newest release.
  - **Ember 1.21.11**: the same performance mods for 1.21.11.
  - **Ember 1.8.9 PvP**: Forge with Entity Culling and PolyPatcher.
- One GitHub Actions workflow (`.github/workflows/ember-windows.yml`) builds a
  Windows installer (`EmberLauncher-Setup.exe`) and a portable zip and publishes
  them as the `latest` release.
- A **Download textures** button that puts the five Ember texture packs from
  [ember-client-textures](https://github.com/dabbalotho081-alt/ember-client-textures) into the selected instance.

Modrinth and CurseForge browsing work as in Prism Launcher (CurseForge needs your own API key).

## Code signing policy

See [CODE_SIGNING_POLICY.md](CODE_SIGNING_POLICY.md). Free code signing provided by
SignPath.io, certificate by SignPath Foundation (once the project is accepted).

## Licence and credit

Ember Launcher is licensed under the GNU GPL v3, the same as Prism Launcher; see
[LICENSE](LICENSE) and [COPYING.md](COPYING.md). All credit for the launcher itself goes to the
Prism Launcher, PolyMC and MultiMC contributors.
