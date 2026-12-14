# Code signing policy

Free code signing provided by [SignPath.io](https://about.signpath.io/), certificate by
[SignPath Foundation](https://signpath.org/).

(Until SignPath Foundation accepts this project, release files are not signed yet.)

## What gets signed

Only files built from this repository's own source by GitHub Actions
(`.github/workflows/ember-windows.yml`): the Ember Launcher programs
(`emberlauncher.exe`, `emberlauncher_filelink.exe`) and the installer
(`EmberLauncher-Setup.exe`). Libraries from other projects (Qt, zlib and so on)
are shipped as their projects publish them and are not signed by us.

Every release is approved by hand before it is signed.

## Team

| Role | Member |
|---|---|
| Author (writes code) | Carter Abraham ([dabbalotho081-alt](https://github.com/dabbalotho081-alt)) |
| Reviewer (reviews changes from people without commit access) | Carter Abraham |
| Approver (approves each signing request) | Carter Abraham |

All team members use multi-factor authentication on GitHub and SignPath.

## Privacy

Ember Launcher does not send information to any system unless you ask it to.
It connects only to:

- Microsoft and Mojang, when you sign in with a Microsoft account and to download Minecraft;
- Modrinth and CurseForge, when you browse or download mods and the bundled profiles' mods;
- the Ember friends service (a Cloudflare Worker; by default Ember's, or one you run yourself),
  only after you sign in on the Friends page. It stores your chosen name, your friends list and
  chat messages; an email address is stored only as a salted hash. You can delete your account
  from the Friends page.

The Ember Client mod makes no network connections of its own.

## Uninstalling

The installer adds Ember Launcher to Windows' Apps list, where it can be uninstalled.
The portable version is removed by deleting its folder.
