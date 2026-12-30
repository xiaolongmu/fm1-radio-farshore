# Building Radio Farshore

Run from the repository root with Python 3.12 and Pillow.
The app lives in app/, including the two score headers, radio panels and
voice parameters. The four CHIMERA compilation units are listed in
[fm1.toml](app/fm1.toml). The base/ snapshot includes Windows compiler,
clock and font adaptations and uses the display title for the web UI.

## Host simulator

Set CC to a C compiler executable. On Windows, a .cmd wrapper invoking
Zig 0.13.0 with the command below works when zig is on PATH.

~~~bat
@zig cc %*
~~~

~~~sh
python -m pip install Pillow
python base/tools/build.py app --host
python app/panel_test.py
python app/playlist_test.py
~~~

The simulator, screenshots, test audio and logs stay under app/build/.
Host tests do not connect to a device.

## Device

Use JieLi pi32v2 (tested with Windows 2.5.3) and the
[AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK/tree/d179b4484759423312073f5fbb232501aa491047).
Set JIELI_TOOLCHAIN to the toolchain directory containing bin/, AC79_SDK
to the SDK checkout, and JIELI_DOCKER to 0 for native Windows tools.

~~~sh
python base/tools/build.py app
~~~

The local test package is app/build/radio-farshore.fwsc. The build also
refreshes firmware.json. There is no automatic installation or publication.

## Browser target

Activate Emscripten (tested with emsdk 7.0.5) and use Python in UTF-8 mode.

~~~sh
python -X utf8 base/tools/build.py app --web
python -X utf8 app/web/offline.py
~~~

Open app/build/Radio-Farshore-Player.html for the player alone, or serve the module build over
loopback with the following command and visit http://127.0.0.1:8765/.

~~~sh
python -m http.server 8765 --bind 127.0.0.1 --directory app/build/emu
~~~

Click the orange power button to enable audio. The receiver directory is
read from the same station tables as the firmware. The shortcut buttons
send encoder and key events to the WebAssembly host simulator. The page
needs no hardware connection. The optional external voice reader is omitted.

The private preview includes development scores. Keep both outputs local.
Before public deployment, check the firmware ID, musical sources, site
links, hardware installation and recovery. Serve the web player over HTTPS.
Do not deploy the compiler object directories under app/build/emu/.

## Beta USB installer

Use the app-specific builder below for Radio Farshore. It embeds the versioned
package, checks its identity and includes fm1-base's Web MIDI updater. The
development package without a version suffix is not used. Match the version
in app/fm1.toml before packaging.

~~~sh
python -X utf8 base/tools/build.py app --release 0.1.0
python -X utf8 app/web/installer.py
~~~

Open app/build/Radio-Farshore-Installer.html in desktop Edge or Chrome.
Connecting requests MIDI SysEx access and queries device identity. Writing
requires a second device check and explicit confirmation. The installer
does not create backups. Only the V15/V16 stock files pinned in fm1pkg.js
are accepted for restoration. The browser tests simulate MIDI and never
contact hardware. They require Node, Playwright and Microsoft Edge.

~~~sh
node app/web/installer_test.cjs
~~~

For a local website, build the browser player first, then run the following
after building the versioned package. Open app/build/Radio-Farshore.html
directly or serve app/build/site. Both use the same Play and Install tabs.
The builder refreshes generated files and preserves unrelated files. Use a
clean output directory for distribution. Legacy emu/ and install/ links
redirect to the matching tab.

~~~sh
python -m pip install Markdown==3.8.2
python -X utf8 app/web/installer.py --site
node app/web/installer_test.cjs --tabs
python -m http.server 8766 --bind 127.0.0.1 --directory app/build/site
~~~

Verify installation, restoration and interruption recovery on a real FM-1
before publication. This snapshot has only been tested against mock Web MIDI.

## Staging the website

After the browser and versioned firmware builds, run
`python -X utf8 app/web/installer.py --pages` to refresh docs/ for GitHub
Pages. The site includes the beta firmware, its checksum, license notices
and an offline HTML entry point. The user manual is rendered from README.md,
from First listen through the section before Development. Regenerate the
site after editing those instructions or changing the firmware version.

Compare docs/index.html with app/build/Radio-Farshore.html and verify the
firmware against docs/firmware/SHA256SUMS before sharing. GitHub Pages serves
the docs/ directory on main. Pushing changes there updates the public site.
