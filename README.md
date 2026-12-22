# AtriBridge

A small Windows tray app that lets the [AtriHord](https://github.com/AtriHord/AtriHord) **music page** play through **Windows Spatial Sound**
(Dolby Atmos for Home Theater, DTS:X, Windows Sonic), including the **height speakers**. A browser
is only handed the 7.1 bed of such a device; this app is handed the objects.

```
music page --(ws://127.0.0.1:47321, float32 stereo)--> atribridge --(ISpatialAudioClient)--> speakers
```

* **Stereo** - the front pair only.
* **All** - every ear-level speaker at the same level (left-side speakers get L, right-side ones R,
  the centre gets (L+R)/2). The **Heights** switch adds the height speakers the same way. LFE stays silent.

## Use

1. Windows Sound settings: pick your AV receiver / TV output and switch on *Dolby Atmos for Home
   Theater* (or DTS:X / Windows Sonic) for it.
2. Run `atribridge.exe` (from anywhere, e.g. Downloads: it moves itself to `%LOCALAPPDATA%\AtriBridge\`, takes
   `spatial-bridge.conf` along and deletes the original, so *Start with Windows* and the self-update never point into a
   folder that gets cleaned out; `--no-move` keeps it in place). The file name is fixed (`atribridge.exe`), so a download named `atribridge-1.4.0@music.example.org.exe` loses its
   version and address there, after the app has read the address. On the very first start it asks once whether to add a Start menu entry (a shortcut in the user's Programs
   folder; the "asked" flag is `HKCU\Software\AtriBridge\StartMenuAsked`); the tray menu's *Show in the Start menu* changes it later. A tray icon appears (right-click: status, *Start with Windows*, *Quit*).
   Windows SmartScreen may warn about an unsigned app; the source is here, build it yourself if in doubt.
3. Open the music page. The output button in the player bar changes to e.g. `7.0.4 all` (ear-level speakers plus 4 heights, with the Heights switch on; with it off `7.0 all`); while the
   app is connected the browser's own output is silent and the app plays.

The app follows the Windows default output: when you switch it (or Steam Remote Play does), the stream reopens on the new
device within a second.

The app listens on `127.0.0.1` only and accepts connections from the AtriHord site it was
downloaded from and from localhost pages (add more with `--origin URL` or `origin=` in `spatial-bridge.conf`).

## Build

Visual Studio 2022 Build Tools (C++ workload), then `build.cmd`. No other dependencies.
`tools/ws_test.py` drives the app in `--null` mode (no audio output) to check receiving and resampling.

## Options

`--port N` (default 47321), `--origin URL`, `--null` (receive and measure only; writes `atri-null.log`), `--normal-priority`.

## Updates

The app updates itself. Thirty seconds after it starts, and every six hours after that, it reads a small signed
manifest (`latest.json`) from an update source, and if the version there is newer it downloads the exe, checks it,
swaps itself in place and restarts. It waits for a pause in the audio first, so the music is never cut. The tray
menu has *Check for updates now*.

**The app updates from the server it was downloaded from.** An AtriHord server saves the download as
`atribridge-<version>@<its address>.exe`. On the first start the app reads the address from that name; if the file was
renamed, it reads the source address Windows keeps with a download. It writes `server=https://your.server` to
`spatial-bridge.conf` next to the exe, which stands for two things: updates come from
`https://your.server/api/public/spatial-bridge/latest.json`, and that site's music page may connect. Running a newer
download from another server switches to that one; the earlier site may still connect. A copy downloaded from a GitHub
release page updates from that project's releases. There is no built-in address: a copy that knows no source (built by
hand, copied from a stick) does not look for updates until it is given one.

`spatial-bridge.conf` (the autostart carries no arguments), any of:

```
server=https://your.server
update-url=https://your.server/api/public/spatial-bridge/latest.json
update-github=OWNER/REPO
origin=https://another.music.page
update=off            # never check on its own (the tray item still works)
```

`--update-url URL`, `--update-github OWNER/REPO`, `--origin URL` and `--no-update` do the same for one run.

**Safety.** HTTPS only, and an update is installed only if the exe's SHA-256 matches the manifest *and* the
manifest's ECDSA P-256 signature verifies against the public key compiled into the app (`src/update_pubkey.h`).
A hacked server or release page cannot push code, and older versions are refused. The program folder must be
writable (it is, in your user folder; not in `Program Files`).

**Releasing** (maintainer): bump `kVersion` in `src/main.cpp`, build, then

```
python tools/publish.py --exe out/atribridge.exe --version X.Y.Z --key PATH/update_private.pem --out release/
```

and put `release/latest.json` + `release/atribridge.exe` on the server or the GitHub release. Keep the
private key out of the repository and backed up; `tools/make_pubkey_header.py KEY.pem` regenerates the public
half for a new key (apps built with the old key then cannot update to builds signed with the new one).

Checklist:

1. Bump `kVersion` in `src/main.cpp`, and `version` in `extension/manifest.json` if the extension changed; build.
2. `python tools/publish.py ...` (above) writes the signed `release/latest.json` and exe.
3. Zip the extension with `manifest.json` at the zip root:
   `Compress-Archive -Path extension\* -DestinationPath atribridge-extension.zip`.
4. GitHub release, tag `vX.Y.Z`, with `atribridge.exe`, `latest.json` and `atribridge-extension.zip` attached. AtriHord
   servers read `releases/latest/download/latest.json`, so every release must carry all three, an extension-only one too.
   Servers pick the release up within ten minutes and hand it to their users' installed copies.
5. The extension has no update channel: users download the zip again, unzip it and press reload on its card.

## Scheduling

The audio thread registers with the Windows Multimedia Class Scheduler (task "Pro Audio", critical priority; falls
back to "Audio", then to plain time-critical thread priority) and the network thread runs above normal, so
heavy load from a game or a render does not make the sound crackle. `--normal-priority` turns that off.

MIT licence.

## Browser extension: upmix YouTube, YouTube Music, any tab

`extension/` is a Chrome / Edge (MV3, version 116+) extension that captures the audio of the current tab and
upmixes it to 5.0, 7.0 or 9.0, or with the bridge to 5.0.2 ... 9.0.6 (`.2` = TFL TFR, `.4` adds TBL TBR,
`.6` = TFL TFR TML TMR TBL TBR; 9.0 adds two wide speakers, 7.0 adds back speakers, no LFE anywhere).
Load it unpacked (`chrome://extensions`, Developer mode, Load unpacked, pick `extension/`), open the
tab, click the icon, pick a layout, press Upmix. The tab's own sound is muted while captured.

- **Without the bridge** (5.0, 7.0, 9.0): the upmix goes to the browser's own output as discrete channels,
  so Windows has to be set to 5.1 / 7.1 for the output. A browser plays 8 channels at most, so 9.0 is folded
  to 7.0 (the wides go into the front pair); use 9.0.2 or more with the bridge for real wides.
- **With the bridge** (anything with `.2/.4/.6`): the extension sends one channel per speaker to
  `ws://127.0.0.1:47321` (`{"type":"hello","rate":48000,"speakers":"FL,FR,..."}`, then interleaved float32
  frames). The bridge plays each as a static Spatial Sound bed object where Windows has one (FL FR FC SL SR
  BL BR TFL TFR TBL TBR), as a positioned dynamic object where it has none (FWL FWR TML TMR; needs the
  device to offer dynamic objects), and folds a speaker into the nearest bed speaker when neither is
  available. The extension reports the object count the device offers and warns when a layout needs more.
- **Your AtriHord site** takes part (pausing, bridge hand-over) once you open the popup there and tick
  "Pause the other tabs"; only YouTube and YouTube Music are built in, any other site is asked for.
- **Always upmix a site** (popup, tick "Always upmix <site> with this layout"): the page's own `<video>` / `<audio>`
  is routed through the upmix inside the page (`extension/inpage.js`) as soon as it plays, with no click and no tab
  capture; the popup shows the state (bridge connected, waiting for a click on the page, the bridge in use by another
  page, ...) and Stop / Upmix this tab switch it off and on for that tab. Without a rule, the button and
  Alt+Shift+U upmix the tab by capture instead, which Chrome only allows after one click or key per tab. Cross-origin
  media without CORS plays silence through Web Audio; YouTube's streams are fine.
- The upmix has no settings: every speaker plays its side of the stereo at the full level (left-side speakers
  get L, right-side speakers R, the centre the mid (L+R)/2, the LFE nothing), like the music page's "all" mode,
  see `extension/upmix-worklet.js`. A speaker the output lacks is not played; without a centre speaker the mid
  is added to FL and FR at -3 dB. (Versions up to 0.6.11 had a Style dropdown with a second, quieter "Ambience"
  matrix; it was removed in 0.6.12.)
- **One owner at a time:** the bridge serves one client, the newest connection wins. A page or tab that loses
  the bridge is paused and does not take it back by itself; pressing play on it claims the bridge again. The
  music page and the extension follow the same rule.
- **Untested:** the 9.x layouts (the two wide speakers FWL / FWR, as dynamic objects) have not been verified on
  real 9.x hardware; 5.x and 7.x on a 7.1.4 device are the tested ground.
