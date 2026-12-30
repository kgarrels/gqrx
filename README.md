Gqrx
====

[![CI](https://github.com/gqrx-sdr/gqrx/workflows/CI/badge.svg)](https://github.com/gqrx-sdr/gqrx/actions?query=workflow%3ACI+branch%3Amaster)
[![Build](https://github.com/gqrx-sdr/gqrx/workflows/Build/badge.svg)](https://github.com/gqrx-sdr/gqrx/actions?query=workflow%3ABuild+branch%3Amaster)

Gqrx is an open source software defined radio (SDR) receiver implemented using
the [Qt GUI toolkit](https://www.qt.io/). This version has its own signal
processing and does not need GNU Radio. It works with hardware supported by
[SoapySDR](https://github.com/pothosware/SoapySDR), including RTL-SDR, Airspy,
HackRF, BladeRF and USRP.

Gqrx can operate as an AM/FM/SSB receiver with audio output or as an FFT-only
instrument. There are also various hooks for interacting with external
applications using network sockets.

![Screenshot of the main Gqrx window](resources/screenshots/gqrx-main.png)


Download
--------

Gqrx is distributed as a source code package and binaries for Linux and Mac.
Many Linux distributions provide gqrx in their package repositories.
Alternate Mac support is available through [MacPorts](https://ports.macports.org/port/gqrx/summary) and [Homebrew](https://formulae.brew.sh/cask/gqrx).
Windows support is available through [radioconda](https://github.com/ryanvolz/radioconda#radioconda).

* [Official releases](https://github.com/gqrx-sdr/gqrx/releases)
* [Pre-release builds](https://github.com/gqrx-sdr/gqrx/actions?query=workflow%3ABuild+branch%3Amaster)

Usage
-----

It is strongly recommended to run the `volk_profile` utility before
running gqrx. This will detect and enable processor-specific optimisations and
will in many cases give a significant performance boost.

The first time you start gqrx it will open a device configuration dialog.
Supported devices that are connected to the computer are discovered
automatically and you can select any of them in the drop-down list.

If you don't see your device listed in the drop-down list it could be because:
- The driver has not been included in a binary distribution
- The udev rule has not been properly configured
- Linux kernel driver is blocking access to the device

You can test your device using device specific tools, such as rtl_test,
airspy_rx, hackrf_transfer, qthid, etc.

Gqrx supports multiple configurations and sessions if you have several devices
or if you want to use the same device under different configurations. You can
load a configuration from the GUI or using the `-c` command line argument. See
`gqrx --help` for a complete list of command line arguments.

Tutorials and howtos are being written and published on the website
https://gqrx.dk/


Known problems
--------------

See the bug tracker on Github: https://github.com/gqrx-sdr/gqrx/issues


Getting help and reporting bugs
-------------------------------

There is a Google group for discussing anything related to Gqrx:
https://groups.google.com/g/gqrx
This includes getting help with installation and troubleshooting. Please
remember to provide detailed description of your problem, your setup, what
steps you followed, etc.

Please stick around and help others with their problems. Otherwise, if only
developers provide user support there will be no more time for further
development.


Installation from source
------------------------

The source code is hosted on Github: https://github.com/gqrx-sdr/gqrx

The easiest way is to use [pixi](https://pixi.sh), which installs all
dependencies into the project folder:
<pre>
$ pixi run configure
$ pixi run build
$ pixi run test
$ pixi run run
</pre>
Drivers for RTL-SDR, Airspy, Airspy HF+, USRP and sound card devices are
included. For other devices, add the matching module, e.g.
`pixi add soapysdr-module-hackrf`. On macOS, each build also creates `Gqrx.app`
in the project folder; it uses the libraries of the pixi environment.

To work with Xcode, create a project and open it:
<pre>
$ pixi run xcode
$ open build-xcode/gqrx.xcodeproj
</pre>
Select the scheme `gqrx` to build and run the application. To run the tests,
build `ALL_BUILD` first and `RUN_TESTS` after it. The project is
generated from the CMake files: change those instead of the project settings,
and run `pixi run xcode` again after adding or removing source files.

To build without pixi you need cmake >= 3.18, a C++17 compiler and:
- Qt 5 or Qt 6 with the components Core, GUI, Network, Widgets and Svg (runtime-only)
- SoapySDR and the modules for your devices
- FFTW (single precision)
- VOLK
- PortAudio
- Qt 6 SerialPort (optional, for the TS-890 sync)

<pre>
$ cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
$ cmake --build build
$ ctest --test-dir build
</pre>


Structure of the source code
----------------------------

- `src/input`: reads I/Q data from SDR devices and files
- `src/dsp/core`: filters, resampler, FFT and other building blocks
- `src/dsp`: demodulators, AGC, squelch, RDS and so on, made of these blocks
- `src/receivers`: combine them to a narrow band and a wide band receiver
- `src/interfaces`, `src/portaudio`: recorders, UDP and audio output
- `src/applications/gqrx/receiver.cpp`: connects all of the above. One thread
  reads the input, a second one does all signal processing. `d_mutex` protects
  everything used by the second thread.
- `src/qtgui`, `src/applications/gqrx`: the user interface
- `tests`: tests using synthetic signals; `build/tests/benchmark` measures speed


Comparison with the GNU Radio version
-------------------------------------

This compares `no-gnuradio` (62f96f80) with its parent on `rig-sync`
(77400dfc), which still uses GNU Radio. Measured in December 2026 on an Apple
M2 Pro, release builds, without the GUI and without audio output unless noted.

**Source code.** Lines are without comments and blank lines. Complexity is the
cyclomatic complexity, counted approximately with a small script.

|                                    | GNU Radio | no-gnuradio |
|------------------------------------|-----------|-------------|
| Lines in `src`                     | 28491     | 27530       |
| Lines in the receiver class        | 1428      | 1075        |
| Lines in tests                     | 0         | 680         |
| Complexity of `src`, total         | 3813      | 3927        |
| Complexity of `src`, per function  | 2.87      | 2.85        |

The receiver class is simpler, but filters, resampler, RDS synchronization and
device input are now maintained here. PulseAudio and the native macOS audio
device list were removed.

**I/Q file playback in real time.** CPU instructions per input sample:

| Mode               | Rate     | GNU Radio | no-gnuradio |
|--------------------|----------|-----------|-------------|
| NFM                | 2.4 Msps | 230       | 163         |
| CW                 | 2.4 Msps | 429       | 162         |
| WFM stereo and RDS | 2.4 Msps | 416       | 232         |
| NFM                | 20 Msps  | 130       | 86          |
| CW                 | 20 Msps  | 154       | 86          |
| WFM stereo and RDS | 20 Msps  | 152       | 96          |

There are 3 threads instead of 32 to 56, and 20 to 90 MB of memory are used
instead of about 100 MB. All signal processing runs in one thread, which
limits the maximum speed: 56 to 111 Msps, compared to 37 to 97 Msps with GNU
Radio, which uses 2 to 6 cores for that. GNU Radio is faster in some modes,
e.g. 87 instead of 56 Msps for WFM stereo with RDS and settings for 2.4 Msps.

**SDR hardware.** Both versions were tested with an Airspy (2.5 and 10 Msps)
and an Airspy HF+ (192 to 1475 ksps):

|                                         | GNU Radio | no-gnuradio |
|-----------------------------------------|-----------|-------------|
| All tested sample rates are correct     | yes       | yes         |
| Tuning, gain, restart, reopening        | ok        | ok          |
| FM broadcast with RDS, both devices     | ok        | ok          |
| Instructions per sample, Airspy 10 Msps | 267       | 207         |
| Instructions per sample, HF+ 768 ksps   | 918       | 503         |

FM station levels were the same within 1 dB. The HF+ needs about 1 second,
once 1.8 seconds, to deliver samples after most rate changes. Without gqrx,
using only SoapySDR, it takes up to 1.1 seconds.
With GNU Radio, the GUI can not tune the HF+ above 31 MHz, because it uses only
the first frequency range of the device.

**Energy impact.** Measured with the complete application, i.e. with GUI and
audio output, and SDR hardware. Average of three runs of 4 to 5 seconds:

|                                               | GNU Radio | no-gnuradio |
|-----------------------------------------------|-----------|-------------|
| Airspy 10 Msps, WFM stereo and RDS: impact    | 73        | 49          |
| Airspy 10 Msps, WFM stereo and RDS: CPU power | 998 mW    | 797 mW      |
| Airspy HF+ 768 ksps, AM: impact               | 31        | 29          |
| Airspy HF+ 768 ksps, AM: CPU power            | 184 mW    | 231 mW      |

"Impact" is the POWER column of `top`. In these runs it was practically the
same as the CPU usage in percent, so it does not show if efficiency or
performance cores are used. "CPU power" is the energy that macOS assigns to the
process, divided by the time. At high sample rates no-gnuradio needs about 20%
less power. At low rates the difference is small and in favor of GNU Radio: its
threads ran more on efficiency cores, and the values for no-gnuradio varied
from 195 to 253 mW. Long-term operation was not compared.


Debugging
---------

Debug logging can be enabled by setting the `QT_LOGGING_RULES` environment
variable:

```
QT_LOGGING_RULES="*.debug=true;plotter.debug=false;qt.*.debug=false" gqrx
```

To turn on plotter debugging as well, use the following command:

```
QT_LOGGING_RULES="*.debug=true;qt.*.debug=false" gqrx
```


Credits and License
-------------------

Gqrx is designed and written by Alexandru Csete OZ9AEC, and it is licensed
under the GNU General Public License.

Some of the source files were adapted from Cutesdr by Moe Weatley and these
come with a Simplified BSD license.

The following people and organisations have contributed to gqrx:

* Alex Grinkov
* Alexander Fasching
* Andrea Merello
* Andrea Montefusco, IW0HDV
* Andy Sloane
* Anthony Willard
* Anton Blanchard
* AsciiWolf
* Bastian Bloessl
* Ben Reese
* Bob McGwier, N4HY
* Brandonn Etheve
* charlylima
* Chris Kuethe
* Christian Lindner, DL2VCL
* Clayton Smith, VE3IRR
* Dallas Epperson
* Daniil Cherednik
* Darin Franklin
* Davide Gerhard
* Dominic Chen
* Doron Behar
* Doug Hammond
* Edouard Lafargue
* Elias Önal
* Federico Fuga
* Frank Brickle, AB2KT
* Frank Werner-Krippendorf, HB9FXQ
* Ganael Laplanche
* Gisle Vanem
* Göran Weinholt, SA6CJK
* Grigory Shipunov
* Gwenhael Goavec-Merou
* Herman Semenov
* James Yuzawa
* Jaroslav Škarvada
* Jeff Long
* Jiawei Chen
* Jiří Pinkava
* Joachim Schueth, DL2KCD
* Jon Bergli Heier
* Josh Blum
* Kate Adams
* Kenji Rikitake, JJ1BDX
* Kitware Inc.
* Konrad Beckmann
* Luna Gräfje
* luzpaz
* Marco Savelli
* Markus Kolb
* Michael Dickens
* Michael Lass
* Michael Tatarinov
* Moe Weatley
* Nadeem Hasan
* Nate Temple
* Nick Robinson, KE5YWP
* Nokia
* Oliver Grossmann, DH2WQ
* Pavel Milanes, CO7WT
* Pavel Stano
* Phil Vachon
* Radoslav Gerganov
* Rob Frohne
* Ron Economos, W6RZ
* Ruslan Migirov
* Russell Dwarshuis, KB8U
* Ryan Volz
* Shuyuan Liu
* Stefano Leucci
* Sultan Qasim Khan
* Sylvain Munaut
* Tarmo Tanilsoo
* Tomasz Lemiech
* Timothy Reaves
* Valentin Ochs
* Vesa Solonen
* Vincent Pelletier
* Vladisslav P
* Will Scales
* Wolfgang Fritz, DK7OB
* Youssef Touil
* Zero_Chaos

Some of the icons are from:
- The GNOME icon theme CC-SA 3.0 by GNOME icon artists
- Tango icon theme, Public Domain by The people from the Tango! project
- Mint-X icon theme, GPL by Clement Lefebvre

Also thanks to Volker Schroer and Alexey Bazhin for bringing Funcube Dongle
Pro+ support to GNU Radio and Gqrx.

Let me know if somebody is missing from the list.

Alex OZ9AEC
