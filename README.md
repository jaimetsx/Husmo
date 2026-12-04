# husmo

A simple packet analyzer for Windows, in the spirit of a (much) smaller
Wireshark. Version 0.1 is a command-line tool; a Qt GUI comes next.

```
01:00:00.003750  TCP    192.168.1.10:51234 -> 93.184.216.34:443            54 bytes [SYN]
01:00:00.005000  TCP    93.184.216.34:443 -> 192.168.1.10:51234            54 bytes [SYN, ACK]
01:00:00.008750  ICMP   192.168.1.10 -> 93.184.216.34                      74 bytes [echo request id=1 seq=1]
01:00:00.015000  TCP    192.168.1.10 -> 93.184.216.34                      54 bytes [malformed TCP: invalid header length]
```

## Features (v0.1)

- List network interfaces with their Windows name, description and IPv4 addresses.
- Capture live traffic on one interface; Ctrl+C stops cleanly.
- Read classic `.pcap` files (microsecond and nanosecond, either byte order).
- Decode Ethernet (with 802.1Q VLAN tags), IPv4, TCP, UDP and ICMP.
- One line per packet: time, protocol, addresses and ports, size and details.
- Unsupported and malformed packets are reported, never fatal.
- Output in English or Spanish (`--lang en|es`; defaults to the system language).

Not yet: IPv6 decoding, pcapng, non-Ethernet link types (the Npcap loopback
adapter), capture filters.

## Requirements

- Windows 10 or 11, x64.
- Visual Studio 2022 or later with the **Desktop development with C++**
  workload (MSVC, CMake and Ninja are included).
- [Npcap SDK](https://npcap.com/#download) 1.17, unpacked anywhere
  (default location: `C:\npcap-sdk-1.17`). Needed to build.
- [Npcap](https://npcap.com/#download) installed, to list interfaces and
  capture. Reading `.pcap` files works without it. Install it **without**
  "Restrict Npcap driver's access to Administrators only" to capture as a
  normal user.

GoogleTest 1.17 is downloaded automatically by CMake into the build folder.

## Building

### Visual Studio

Open the folder (**File > Open > Folder**). Visual Studio reads
`CMakePresets.json`: pick a preset (Debug, Release or Debug +
AddressSanitizer) in the toolbar and build.

### Command line

From a **Developer PowerShell for VS**:

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Presets: `debug`, `release` and `asan` (debug build with AddressSanitizer).
The output goes to `build/<preset>/`.

If the Npcap SDK is somewhere else, set the `NPCAP_SDK_DIR` environment
variable or pass `-DNPCAP_SDK_DIR=<path>` when configuring. For a permanent
local override, create a `CMakeUserPresets.json` (ignored by git).

## Usage

```
husmo-cli list                        List the network interfaces
husmo-cli capture <interface> [-c N]  Capture live traffic (Ctrl+C stops)
husmo-cli read <file.pcap> [-c N]     Show the packets of a capture file

Options:
  -c, --count N   Stop after N packets
  --lang en|es    Language of the output (default: the system language)
  -h, --help      Show this help
  -V, --version   Show the version
```

`<interface>` is the number printed by `list`, the device name
(`\Device\NPF_{...}`) or the Windows name (`Ethernet`, `Wi-Fi`).

Packet lines go to standard output and the final summary to standard error,
so the output can be redirected or piped cleanly. Exit codes: 0 success,
1 runtime error, 2 invalid arguments.

### Trying it without real traffic

The build includes `husmo-make-sample`, which writes a synthetic capture with
one packet of each kind husmo displays:

```powershell
.\build\debug\tests\husmo-make-sample.exe sample.pcap
.\build\debug\cli\husmo-cli.exe read sample.pcap --lang es
```

## Project layout

```
core/      husmo_core: parsers, decoder, formatting, pcap files. No Qt, no Npcap.
capture/   husmo_capture: interface listing and live capture through Npcap.
cli/       husmo-cli: argument parsing, messages and the program itself.
tests/     GoogleTest suites, synthetic packet builder and sample generator.
```

Every packet is treated as untrusted input: parsers read through a
bounds-checked `ByteReader` and report malformed data as values, without
exceptions. The test suite includes truncated and invalid packets plus
randomly corrupted frames, and CI runs it under AddressSanitizer.

## License

[MIT](LICENSE)
