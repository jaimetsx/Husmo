# husmo
Packet analyzer with a GUI, similar to a simple Wireshark.

## Environment
- Windows 11, C++20, MSVC 14.52 (Visual Studio Community 2026, v18), CMake + Ninja
  (the ones bundled with Visual Studio; build from a Developer PowerShell).
- Qt's msvc2022_64 build is ABI-compatible with MSVC 14.5x, so it works with VS 2026.
- Npcap SDK at C:\npcap-sdk-1.17 (pass to CMake as NPCAP_SDK_DIR).
- Qt 6 at C:\Qt\6.12.1\msvc2022_64 (pass to CMake as CMAKE_PREFIX_PATH).
- Tests with GoogleTest.

## Architecture
- Keep capture, parsing and presentation separate.
- The core must not depend on Qt; both CLI and GUI use it.
- Parsers take raw bytes and are tested without network or admin rights.
- User-facing text is available in English and Spanish (CLI: --lang en|es,
  default from the system UI language). The Qt GUI must have a Language option
  to switch between them.

## Quality and security
- Every packet is untrusted input: check lengths before reading.
- Use RAII; no manual new/delete (except Qt objects with a parent).
- Compile with /W4 and test with AddressSanitizer (/fsanitize=address).
- The GUI must not run as administrator.
- CI with GitHub Actions on windows-latest.
- Never commit real captures; use synthetic test data.
- Do not include Npcap or its SDK in the repository.

## Workflow
- One version at a time; propose a plan and wait for my approval.
- Do not install anything or request elevation without asking me.
- Run the tests before considering a task done.
- Always talk to me in Spanish and explain important decisions: I want to learn.
- Code, comments, commit messages and docs in English.

## Roadmap
1. v0.1: core and CLI (Ethernet, IPv4, TCP, UDP, ICMP, read .pcap)
2. v0.2: Qt window with interface selector, start and stop
3. v0.3: per-layer detail and hex view
4. v0.4: multiple interfaces and BPF filters
5. v0.5: open and save .pcap from the GUI