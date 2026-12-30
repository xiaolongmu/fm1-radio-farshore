# Radio Farshore

**[▶ Play Online](https://xiaolongmu.github.io/fm1-radio-farshore/#play)**　 ·　 [Install Firmware](https://xiaolongmu.github.io/fm1-radio-farshore/#install)　 ·　 [Download .fwsc](https://xiaolongmu.github.io/fm1-radio-farshore/firmware/radio-farshore-0.1.0.fwsc)　 ·　 [User Manual](#first-listen)

**Beta 0.1.0** · [Download the offline player, installer and illustrated manual](https://github.com/xiaolongmu/fm1-radio-farshore/raw/refs/heads/main/docs/index.html). Save the HTML file and open it in a desktop browser. No hardware is needed to listen.

A simulated world radio for the M-VAVE FM-1. Turn the dial through static until a voice, a music box or a short transmission comes into focus. The receiver synthesizes its broadcasts locally. It works offline.

![Analog receiver](app/docs/img/analog.png) ![Digital spectrum](app/docs/img/digital.png) ![Station dial](app/docs/img/dial-zh.png)

## First listen

1. Start with **MASTER** low. In the browser, click **Power on**. The receiver starts on **Radio Dongfeng, 91.70 MHz**.
2. Turn **PRESETS** one step clockwise for Radio Sakura. Turn **SELECT** a few clicks away and back to hear the signal fade into static.
3. Press **HOME** for the digital spectrum. Tap **OCT +** to find the next station. Hold it to sample several stations.
4. Turn **ALGORITHM** one step to AM. Press **ENV**, tap the **second white key from the left** for the loop antenna, then press **HOME**. Tap the third white key to hear Radio Sicilia at **1161 kHz**.

In the browser, **Switch to AM** followed by **Use loop antenna** does the same without leaving the dial. To return, choose **Switch to FM** and **Use rod antenna**.

## Pages at a glance

| Button | Opens | What to try |
| --- | --- | --- |
| **HOME** | [Receiver](#listening) | Cycle through analog, digital and station dial |
| **ENV** | [Antenna](#antenna) | First white key for the rod, second for the loop |
| **LFO** | [Antenna analyzer](#antenna-analyzer) | Turn KNOB 4 to move both markers |
| **GLO** | [World time zones](#world-time-zones) | Turn KNOB 4 to highlight a UTC offset |
| **SEQ** | [Morse key](#morse-key) | Tap or hold REC to enter letters |

You can jump directly between pages. From a tool page, **HOME** returns to the last receiver view. Press it again to advance to the next view. Dim lights show available controls. Bright lights mark the active page, selection or key.

## Listening

Each press of **HOME** on the receiver cycles through the three views shown above. Changing views keeps the same station and antenna.

- **Analog** — The needle stays in the center while the scale slides beneath it. The dial keeps turning at the edges, but tuning stops at the band limits.
- **Digital** — Watch the peaks move past the center as you tune. Broad FM hills and narrow AM spikes remain visible off center. The level meter follows reception before MASTER, so turning down the speakers leaves the meter moving.
- **Station dial** — The red line and frequency show where you are among the fixed presets. The four values along the bottom follow KNOB 1–4, just like the digital view.

### Finding stations

| Control | Action |
| --- | --- |
| SELECT | Tune one step per click. KNOB 1 sets the step size. |
| ALGORITHM | Switch between FM (87.50–108.00 MHz) and AM (531–1602 kHz). Each band remembers its last frequency. |
| PRESETS | Step through the fixed stations on the current band. The list wraps at both ends. |
| White keys | From the left, select presets 1–8 on FM or 1–4 on AM while on a receiver page. |
| OCT − / OCT + | Tap to seek down or up. Hold to scan, pausing about 1.8 seconds at each signal. Release during a pause to stay there. |
| MASTER | Adjust listening volume independently of receiver gain. |

To cancel a scan, press either OCT button again or tune manually. Seeking wraps around the band. If it makes a full pass without a match, it returns to the starting frequency. **Check the antenna first if seek skips every station.**

### The four knobs

| Knob | Setting | What changes |
| --- | --- | --- |
| 1 · STEP | FM 50, 100, 200, 500 or 1000 kHz · AM 1, 5, 9, 10 or 50 kHz | Smaller steps help center a weak station. |
| 2 · NR | 0–24, initially 0 | Reduce the static under a broadcast. Some hiss remains, especially on AM. |
| 3 · GAIN | −24 to +24 dB in 2 dB steps, initially 0 dB | Bring up weak signals. Strong stations change less. Above +18 dB you may hear extra grain. |
| 4 · BW | 0–24, initially 12 | Turn down for a narrower, darker sound or up for a brighter one. The difference is stronger on AM. |

KNOB 4 temporarily controls the analyzer marker on LFO and the map on GLO. Moving either leaves the listening bandwidth unchanged.

### Preset guide

| White key | FM · MHz | AM · kHz |
| --- | --- | --- |
| 1 | 88.20 · Radio London | 639 · World Service |
| 2 | 91.70 · Radio Dongfeng | 837 · Radio Nomade |
| 3 | 93.70 · Radio Sakura | 1161 · Radio Sicilia |
| 4 | 96.30 · Radio Vostok | 1458 · Air Control |
| 5 | 98.50 · Radio Hilal | |
| 6 | 101.40 · Radio Pixel | |
| 7 | 103.70 · Radio Sunset | |
| 8 | 107.10 · Radio Classic | |

Music can already be playing when you tune in. After that, each station follows its own repeating track order. For pulse leads and square-wave arpeggios, try Radio Pixel.

**Between AM presets**, listen for a two-way call, a numbers station, a short bulletin, a Morse telegram or a fading distant signal. Use SELECT or OCT to find them. They have no preset keys. You can drift away from a conversation and return before locking onto another station. Bulletins repeat three or four times. A telegram ends after one message.

## Antenna

![Telescopic rod for FM](app/docs/img/rod.png) ![Donut loop for AM](app/docs/img/donut.png)

Press **ENV** and count only the white keys from the left. **Key 1** selects the telescopic rod for **FM**. **Key 2** selects the donut loop for **AM**. The same two keys work on **LFO** while the analyzer stays on screen.

The band and antenna are independent. With the wrong antenna you may hear noise pulsing like speech, even at the exact frequency. Change antennas before adjusting GAIN or NR. Press HOME to listen again.

## Antenna analyzer

![Green Smith trace and yellow sweep](app/docs/img/vna-fm.png)

Press **LFO**. The green trace is a simulated Smith chart. The yellow trace shows the sweep across frequency. Turn **KNOB 4** to move both markers and read the frequency and simulated standing wave ratio (SWR) along the bottom. This moves the measurement point without retuning the station. To compare antennas at the same point, alternate the first two white keys.

## World time zones

![World map with UTC+08:00 selected](app/docs/img/world.png)

Press **GLO**. Turn **KNOB 4** in either direction to move the orange highlight. Read the selected UTC offset at the lower left. The map starts at UTC+08:00. Lighter blues identify fractional offsets, including half-hour and quarter-hour zones. Turn past either end to wrap around.

The map shows standard offsets only. It does not track the current time or daylight saving. Exploring it leaves the broadcast playing. Press **HOME** to return.

## Morse key

![Morse decision tree](app/docs/img/cw.png) ![SOS entered with REC](app/docs/img/cw-sos.png)

Press **SEQ**. Follow the tree from the top. A short **REC** press lights a circle (dot). Hold for **200 ms or longer** to light a rectangle (dash). Leave less than 480 ms between marks of one letter, then pause for about half a second to enter it.

Try **SOS**. Tap three times, pause, hold three times, pause, then tap three times and pause. The orange text should read **SOS**.

- A yellow path fades about half a second after a letter is entered.
- An invalid path briefly shows **?** and adds nothing to the text.
- The display keeps the last 16 letters. Leaving SEQ clears the text. REC sounds only on this page.

## Browser controls

Use **Play** and **Install** at the top of the page. Switching to Install pauses the receiver. Return to Play to resume at the same frequency with the same mute and LCD settings. Direct links can end in `#play` or `#install`.

### Install on an FM-1

1. Back up any sounds and settings you want to keep. Use desktop Chrome or Edge and a USB data cable.
2. Turn down the volume, connect one powered FM-1 and close other MIDI apps. Choose **Install**, then **Connect FM-1** and grant MIDI and SysEx access.
3. Check the device and firmware ID. Select **Review install**, confirm your backup and click **Install firmware**. Keep the device powered and connected until restart is verified. Play is locked while writing.

### Play in the browser

- Click the screen or **Enlarge LCD** for a larger live view. Drag its title bar to keep the controls in reach. Press **Esc** to close it. The built-in screen scales with the panel. The enlarged view uses the original LCD pixels.

- Drag a knob vertically or scroll over it. Click **Previous preset** or **Next preset** to step between fixed stations. Click a station row from a receiver view to go straight to it.
- The label below the scale shows the **current** antenna. The antenna button names the **other** one. It turns orange when switching would improve reception and works on every page.
- With keyboard shortcuts enabled and the virtual panel focused, use **Q W E R T Y U I** for the first eight white keys, **Z / X** for OCT − / +, **Esc** for HOME and **O** for REC. On ENV or LFO, **Q / W** choose the rod or loop.
- On a phone, turn sideways for larger controls. In portrait, use the station list and the two switch buttons below the dial.

### Restore the original firmware

Back up your work before changing firmware. Radio Farshore cannot read your other firmware’s projects or make a backup. Installing or restoring firmware can overwrite saved data.

1. Download an original FM-1 V15 or V16 package from [M-VAVE](https://www.m-vave.com/download).
2. Open **Install** in desktop Chrome or Edge. Connect one powered FM-1 and expand **Restore M-VAVE firmware**.
3. Select the original package. Check the detected version and device before confirming. Keep the cable connected until the restart is verified.

If the restart cannot be confirmed, check the display and reconnect to read the firmware ID. Include your browser, previous firmware, and the last message in **Connection help & log** when reporting an issue.

## Development

This beta uses firmware ID `FM-1_099000100`. For test feedback, include the station, the control you used and what you heard or saw. This is a beta build. Back up your data before testing on hardware.

See [build and test notes](BUILD.md), [music inventory](app/music/SOURCES.md)
and [license notices](LICENSE).

## Credits

Adapted from [FM-1 Chimera Vocal](https://github.com/shan-sherif/fm-1-chimera-vocal/tree/482e18add3e94443bc18b3731ff6105518549543)
by Shan-Sherif, based on [CHIMERA](https://github.com/jamesondh/chimera-vocal-synth)
by Jameson Hodge. The platform uses [fm1-base](https://github.com/tidelands/fm1-base)
by Charles Vestal and [felucca-bsp](https://github.com/hugelton/felucca-bsp)
by Leo Kuroshita. See [platform credits](base/CREDITS.md).

An independent project by xiaolongmu. M-VAVE and FM-1 belong to their respective owners.
