# husmo

A simple packet analyzer for Windows, in the spirit of a (much) smaller
Wireshark. It has a Qt window in English and Spanish, and a command-line tool
built on the same core.

```
No.  Time             Protocol  Source              Destination         Length  Info
1    22:36:56.963866  TCP       192.168.1.10:51234  93.184.216.34:443   54      SYN
2    22:36:56.967342  TCP       93.184.216.34:443   192.168.1.10:51234  54      SYN, ACK
3    22:36:57.061113  ICMP      192.168.1.10        93.184.216.34       74      echo request id=1 seq=1
```

## Features

- **Window (husmo-gui)**: pick a network interface, start and stop the
  capture, and watch packets arrive in a table that follows new traffic.
  Malformed packets are highlighted; a status bar counts packets.
- **Packet detail**: selecting a packet shows its layers and fields as a tree
  (Ethernet, IPv4, TCP/UDP/ICMP, data and padding) and its bytes as a hex
  dump. Selecting a layer or field highlights the bytes it came from.
- **English and Spanish**: the *Language / Idioma* menu switches instantly,
  without restarting, and remembers the choice. The first start follows the
  Windows display language.
- Decodes Ethernet (with 802.1Q VLAN tags), IPv4, TCP, UDP and ICMP, including
  oversized outgoing segments produced by TCP segmentation offload.
- Unsupported and malformed packets are reported, never fatal.
- Never runs as administrator: it refuses to start elevated. Npcap lets normal
  users capture.
- **Command line (husmo-cli)**: lists interfaces, captures and reads `.pcap`
  files, printing one line per packet, or every layer and a hex dump with
  `--detail`.

Not yet: IPv6 decoding, capture filters, and
opening or saving files from the window (see the roadmap below).

## Requirements

- Windows 10 or 11, x64.
- Visual Studio 2022 or later with the **Desktop development with C++**
  workload (MSVC, CMake and Ninja are included).
- [Qt](https://www.qt.io/download-qt-installer-oss) 6.7 or later for MSVC
  x64, with the Qt Linguist tools (default location:
  `C:\Qt\6.12.1\msvc2022_64`). Only needed for the window.
- [Npcap SDK](https://npcap.com/#download) 1.17, unpacked anywhere
  (default location: `C:\npcap-sdk-1.17`). Needed to build.
- [Npcap](https://npcap.com/#download) installed, to list interfaces and
  capture. Install it **without** "Restrict Npcap driver's access to
  Administrators only" to capture as a normal user.

GoogleTest 1.17 is downloaded automatically by CMake into the build folder.

## Building

### Visual Studio

Open the folder (**File > Open > Folder**). Visual Studio reads
`CMakePresets.json`: pick a preset (Debug, Release or Debug +
AddressSanitizer) in the toolbar, then choose **husmo-gui.exe** as the startup
item and run it.

### Command line

From a **Developer PowerShell for VS**:

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
.\build\debug\gui\husmo-gui.exe
```

Presets: `debug`, `release` and `asan` (debug build with AddressSanitizer).
The output goes to `build/<preset>/`. After each build, `windeployqt` copies
the Qt libraries next to `husmo-gui.exe`, so it also starts with a double
click.

If Qt or the Npcap SDK are somewhere else, set the `QT_ROOT_DIR` or
`NPCAP_SDK_DIR` environment variables, or pass `-DHUSMO_QT_DIR=<path>` and
`-DNPCAP_SDK_DIR=<path>` when configuring. For a permanent local override,
create a `CMakeUserPresets.json` (ignored by git). To build without the
window, pass `-DHUSMO_BUILD_GUI=OFF`.

## Using the window

1. Choose the interface in **Interface** (your Ethernet or Wi-Fi adapter shows
   its IPv4 address next to the name).
2. Press **Start** (F5). Packets appear as they arrive; scroll up to stop
   following new ones, scroll to the bottom to follow again.
3. Press **Stop** (F6). **Clear** empties the table.
4. Switch the language at any time in **Language** / **Idioma**.

## Translations

Window texts are marked with `tr()` in the code. The Spanish catalog is
`gui/translations/husmo_es.ts`:

```powershell
cmake --build --preset debug --target update_translations   # add new texts to the .ts
linguist gui\translations\husmo_es.ts                       # translate them
```

The build compiles the catalog into the executable, and a test fails while
any text is left untranslated. Packet descriptions (such as "echo request")
come from the core library, which has its own English and Spanish tables.

## Command-line tool

```
husmo-cli list                             List the network interfaces
husmo-cli capture <interface> [-c N] [-d]  Capture live traffic (Ctrl+C stops)
husmo-cli read <file.pcap> [-c N] [-d]     Show the packets of a capture file

Options:
  -c, --count N   Stop after N packets
  -d, --detail    Show every layer and a hex dump of each packet
  --lang en|es    Language of the output (default: the system language)
```

`<interface>` is the number printed by `list`, the device name or the Windows
name (`Ethernet`, `Wi-Fi`). Packet lines go to standard output and the final
summary to standard error. With `--detail`, each packet line is followed by
its layers and fields and a hex dump. To try it without real traffic, generate a
synthetic capture:

```powershell
.\build\debug\tests\husmo-make-sample.exe sample.pcap
.\build\debug\cli\husmo-cli.exe read sample.pcap --lang es
```

## Project layout

```
core/      husmo_core: parsers, decoder, per-layer detail, hex dump, formatting,
           pcap files. No Qt, no Npcap.
capture/   husmo_capture: interface listing and live capture through Npcap.
gui/       husmo-gui: Qt window, capture thread, packet and detail models, hex
           view, translations.
cli/       husmo-cli: argument parsing, messages and the program itself.
tests/     GoogleTest suites, synthetic packet builder and sample generator.
```

Every packet is treated as untrusted input: parsers read through a
bounds-checked `ByteReader` and report malformed data as values, without
exceptions. The tests include truncated and invalid packets plus randomly
corrupted frames, and CI runs them under AddressSanitizer.

## Roadmap

- [x] v0.1 core and command line
- [x] v0.2 Qt window with interface selector, start and stop, English/Spanish
- [x] v0.3 per-layer detail and hex view
- [ ] v0.4 multiple interfaces and BPF filters
- [ ] v0.5 open and save `.pcap` from the window

## License

[MIT](LICENSE)
