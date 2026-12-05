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

- **Window (husmo-gui)**: a start page lists the network interfaces as
  cards; tick one or more, optionally type a capture filter, and start.
  Packets arrive in a table that follows new traffic, tinted by protocol
  (TCP, UDP, ICMP, other IPv4, ARP; malformed packets in red). The status bar
  shows the state, the interfaces, the packet counts and the capture time.
- **Several interfaces at once**: each interface is read on its own thread
  and the packets are merged into one table, with an Interface column. If one
  interface fails, the others keep capturing.
- **BPF capture filters** (`tcp port 443`, `udp and not port 53`,
  `host 192.168.1.1`...): checked as you type, then applied by the Npcap
  driver, so filtered-out packets never reach husmo.
- **Packet detail**: selecting a packet shows its layers and fields as a tree
  (Ethernet, IPv4, TCP/UDP/ICMP, data and padding) and its bytes as a hex
  dump. Selecting a layer or field highlights the bytes it came from.
- **English and Spanish**: the *Language / Idioma* menu switches instantly,
  without restarting, and remembers the choice. The first start follows the
  Windows display language.
- **Light and dark mode**, following Windows. The window remembers its size,
  the panel sizes, the chosen interfaces and the filter.
- Decodes Ethernet (with 802.1Q VLAN tags), IPv4, TCP, UDP and ICMP, including
  oversized outgoing segments produced by TCP segmentation offload.
- Unsupported and malformed packets are reported, never fatal.
- Never runs as administrator: it refuses to start elevated. Npcap lets normal
  users capture.
- **Command line (husmo-cli)**: lists interfaces, captures on one or more
  of them and reads `.pcap` files, printing one line per packet, or every
  layer and a hex dump with `--detail`. Both capture and read accept a BPF
  filter.

Not yet: IPv6 decoding, display filters, and opening or saving files from the
window (see the roadmap below).

## Requirements

- Windows 10 or 11, x64.
- Visual Studio 2022 or later with the **Desktop development with C++**
  workload (MSVC, CMake and Ninja are included).
- [Qt](https://www.qt.io/download-qt-installer-oss) 6.7 or later for MSVC
  x64, with the Qt SVG module and the Qt Linguist tools (default location:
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

1. On the start page, tick the interfaces to capture on. Each card shows the
   Windows name, the adapter and its IPv4 addresses; on the first start the
   adapters with an IPv4 address are preselected.
2. Optionally type a capture filter in the bar at the top (Ctrl+L), such as
   `tcp port 443`. A green border means it is valid, a red one that it is not
   (hover over it to see why). Leave it empty to capture everything.
3. Press **Start capture** (F5, or Enter in the filter). Packets appear as
   they arrive; scroll up to stop following new ones, scroll to the bottom to
   follow again. Select a packet to see its layers and its bytes below.
4. Press **Stop** (F6). **Clear** empties the table, and **Interfaces**
   (Ctrl+I) goes back to the start page.
5. Switch the language at any time in **Language** / **Idioma**.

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
husmo-cli list                              List the network interfaces
husmo-cli capture <interface>... [options]  Capture live traffic (Ctrl+C stops)
husmo-cli read <file.pcap> [options]        Show the packets of a capture file

Options:
  -f, --filter F  Keep only packets that match the BPF filter F
  -c, --count N   Stop after N packets
  -d, --detail    Show every layer and a hex dump of each packet
  --lang en|es    Language of the output (default: the system language)
```

`<interface>` is the number printed by `list`, the device name or the Windows
name (`Ethernet`, `Wi-Fi`). Give several to capture on all of them at once:
each line then starts with the interface it came from. Filtering needs
Npcap, also for `read`; without `-f`, reading files works without it.

```powershell
husmo-cli capture Ethernet Wi-Fi -f "tcp port 443 or udp port 53"
husmo-cli read sample.pcap -f icmp
```

Packet lines go to standard output and the final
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
capture/   husmo_capture: interface listing, live capture and BPF filters
           through Npcap, and MultiCapture, which reads several sources at once.
gui/       husmo-gui: Qt window, start page, filter bar, capture thread, packet
           and detail models, hex view, theme, icons, translations.
cli/       husmo-cli: argument parsing, messages and the program itself.
tests/     GoogleTest suites, synthetic packet builder and sample generator.
```

Every packet is treated as untrusted input: parsers read through a
bounds-checked `ByteReader` and report malformed data as values, without
exceptions. The tests include truncated and invalid packets plus randomly
corrupted frames, and CI runs them under AddressSanitizer. The BPF filter
tests need Npcap's `wpcap.dll`, so they run on machines with Npcap installed
and are skipped on CI runners, which only have the SDK.

## Roadmap

- [x] v0.1 core and command line
- [x] v0.2 Qt window with interface selector, start and stop, English/Spanish
- [x] v0.3 per-layer detail and hex view
- [x] v0.4 multiple interfaces and BPF filters, redesigned window
- [ ] v0.5 open and save `.pcap` from the window

## License

[MIT](LICENSE)
