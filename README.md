# EVI for FM-1

Free firmware that turns the **M-VAVE FM-1** into a synth for wind controllers, based on the **Steiner-Crumar EVI**.

![The FM-1 running EVI, in the browser version](docs/img/panel.png)

- **[Play it in the browser](https://arocchi.github.io/fm1-evi/play.html)** (Chrome or Edge if you want to use MIDI)
- **[Install it on your FM-1](https://arocchi.github.io/fm1-evi/#install)**
- **[Listen to some presets](https://arocchi.github.io/fm1-evi/#sounds)**

> **This is a beta, install it at your own risk.** So far it has been tested on one FM-1, with an Akai EWI USB. Before you start, read
> [how to go back to the stock firmware](#going-back-to-the-stock-firmware).

## The synth

One oscillator (sawtooth, square or rectangular), a 4-pole low-pass filter based on the SSM2040
chip, and an amplifier. There are no envelopes.

The controls work as on the original Crumar. This is what its manual says they do:

- **S.E.D.** (Spectral Energy Distribution): towards −, breath mostly changes the loudness, with a small amount of
  filtering. Towards +, the sound is heavily filtered: the louder, the brighter.
- **BR. LEV.**: the cutoff frequency of the filter when you are not blowing. This also determines how bright the sound
  gets at maximum breath. With S.E.D. towards −, it works more like a volume control.
- **RES.**: the resonance of the filter. It has the most effect with S.E.D. towards +.
- **DBL**: sawtooth and rectangular waves together. The duty cycle of the rectangular wave is slowly modulated, for a
  "rolling" sound.

I added a few things that the Crumar didn't have:

- 35 factory presets and 32 user presets
- Delay and reverb
- Rate, depth and LFO waveform for DBL. The mod matrix can make the rate follow the note
- Presets can be shared as a QR code

![Six screens: Synth, Wave, DBL settings, FX, Save and Share](docs/img/screens.png)

### How close is it to the original?

I don't have access to an original Crumar EVI, so I used its [manual](https://www.drtomrhea.com/resources) and the
SSM2040 datasheet. When no official information was available, I decided the settings by ear, also using
recordings. You can change these settings by pressing SEL. The screen shows which ones come from the manual and which
ones I set by ear.

If you own a Crumar EVI and want to help, please [open an issue](https://github.com/arocchi/fm1-evi/issues).

## On a computer or a phone

There are test versions of EVI as a VST3 plugin and an app for Windows, and as an Android app, on the
[Releases page](https://github.com/arocchi/fm1-evi/releases). They have the same panel, sounds and mod matrix as the firmware.
See [plugin/README.md](plugin/README.md).

## Installing

You need an FM-1, a USB data cable, and Chrome or Edge.

1. Download the stock firmware, in case you want to go back (see below).
2. Connect the FM-1 to your computer, without a hub. Close other apps that use MIDI.
3. Open [the install page](https://arocchi.github.io/fm1-evi/#install), press **Install**, and allow MIDI if the browser
   asks. It takes about a minute. Don't unplug the FM-1 or close the page until it's done.

You can also install it from the command line. Download the `.fwsc` file from the Releases page, then:

```
pip install -r requirements.txt
python3 tools/fm1_install.py --info                 # checks that it finds the FM-1
python3 tools/fm1_install.py evi-fm1-0.9.0.fwsc
```

### Going back to the stock firmware

| Your FM-1 came with | What to do |
| --- | --- |
| **V15** | Download V15 from [the Internet Archive](https://web.archive.org/web/20261009203224id_/https://yms-file-store.oss-cn-hongkong.aliyuncs.com/software/firmware/FM-1.fwsc), then use "Back to the stock firmware" on the install page |
| **V16** (most newer ones) | Download "PC Firmware" from [m-vave.com](https://www.m-vave.com/download), then use `tools/fm1_rescue.sh` on a Mac or on Linux |

If the FM-1 fails to start twice, it starts in safe mode: there is no sound, but you can install a firmware again. If it
fails four times, use `tools/fm1_rescue.sh`.

## Playing

I tested it with an Akai EWI USB. The EWI USB is plugged into a [CME H2MIDI Pro](https://www.cme-pro.com/h2midi-pro/), a USB host
MIDI interface, and its MIDI OUT goes to the MIDI IN jack of the FM-1. Other wind controllers should work too, but I haven't
tested them.

Breath is CC2. If your controller uses something else, press GLO twice to open Setup: it shows the MIDI messages coming in,
and you can pick another CC or aftertouch. Pitch bend works as the TM pad of the original.

| Button | What it does |
| --- | --- |
| **HOME** | BR. LEV., RES., S.E.D. and waveform. Press again for volume and live wave |
| **ENV** | Tuning and portamento. Press again for the TM pad, and again for the mod matrix |
| **SEL** | Advanced settings, like the filter drive and the DBL rate and depth |
| **FX** | Delay and reverb |
| **GLO** | Breath curve. Press again for the MIDI setup, the controls, and to share the preset as a QR code |
| **PLAY** | Portamento on and off (or use CC65, or a glide strip on CC5) |
| **SAVE** | Save the preset: pick a name with KNOB 1–4 and a slot with PRESETS, then press SAVE again |

### Mod matrix

The Mod page (press ENV three times) lets the bite sensor, a pedal, the breath or the note change other settings. It has six slots:
1 to 4 are saved with the preset, and ALL1 and ALL2 work on every preset. Pick a slot with KNOB 1, then set:

- **SOURCE**: BREATH, BITE, NOTE, PEDAL, AUX 1 or AUX 2. The screen shows the CC of each, like BITE (CC1). Pitch bend always goes to the TM pad.
- **DEST**: BR. LEV., RES., S.E.D., DRIVE, pitch, VOL., DBL depth, DBL rate, delay mix, reverb mix or PORT.
- **AMOUNT**: how far the setting moves at full bite or full breath. It can be negative. For NOTE, it is the change per octave,
  starting from C4.

NOTE changes nothing at C4: it adds above it and subtracts below. So set the knob while you play C4. NOTE is the pitch you hear, with OCTAVE, TUNE, portamento, pitch bend and other slots that move the pitch. To BR. LEV., +100% is full key tracking: the
filter goes up an octave when the note does. To DBL rate, +100% doubles the rate every octave, as in Pastorius.

Each input has its own colour. On the other pages, a knob that inputs are moving shows a pie: one slice per input, dark for how
far it can go and bright for where it is now. The number shows the current value. If several inputs move the same knob, the
number's colour changes from one to the next once a second, and stays longer on the ones that move it more.

For example, BITE to BR. LEV. at +1.0 on Growly Old Sax stops high notes from dropping an octave while you bite.

An EWI USB sends its bite as pitch bend. To use it here, set **Bite CC2** to modulation (CC1) in Akai's Aria software.

BITE is on CC1, PEDAL on CC4, and AUX 1 and AUX 2 are off. To change that, press GLO three times to open Controls: it shows
the MIDI messages coming in, and each knob picks a CC or aftertouch. This is the same for every preset.

### Glide strip

The glide strip of an EWI4000s or EWI5000 sends CC5. It turns portamento on while you touch it: the higher the value, the
longer the portamento, up to the time set with PORT. If your controller also sends CC65, that turns it on and off instead.

### Presets

Factory presets are P01 to P35 and can't be overwritten. Yours are U01 to U32.

To load a shared preset, paste its code into the browser version. `tools/preset_code.py photo.jpg` reads the code from a
photo of the screen.

## Building

```
tests/run_tests.sh       # all the tests
web/emu/build.sh         # the browser version: build/emu/EVI.html
```

To build the firmware, see [BUILDING.md](BUILDING.md). To contribute, see [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

This is a fork of **[FM-1 Windsynth](https://github.com/jcroft/fm1-windsynth)** by Jeff Croft. It uses its MIDI wind control,
effects, preset system and browser version. It also builds on:

- [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments): FM-1 platform and installer
- [X0X](https://github.com/charlesvestal/fm1-x0x) and [FoMni](https://github.com/charlesvestal/fm1-fomni) by Charles Vestal
- [FiMba-1](https://github.com/jadamsowers/fm1-fimba) by Adam Sowers
- [pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm), the compiler, and
  [fm1-emu](https://github.com/joakimeriksson/fm1-emu), the emulator used for testing

EVI voice by Alessio Rocchi, written with the help of Claude.

## License

The firmware is under the **GPL-3.0** license. The EVI voice (`firmware/src/evi/evi.c` and `evi.h`) is also available under the
**MIT** license, so you can use it in other projects. [LICENSING.md](LICENSING.md) has the details for each file.

Steiner, Crumar, EVI, M-VAVE and FM-1 are names of their respective owners. This project is not affiliated with any of them.
