# BitTorrentClient

A CLI BitTorrent client written from scratch in **C++20** to explore asynchronous networking with **Boost.Asio** coroutines and the BitTorrent protocol internals.

[![Build & Test](https://github.com/saintSour/BitTorrentClient/actions/workflows/ci.yml/badge.svg)](https://github.com/saintSour/BitTorrentClient/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg?logo=cplusplus)
![CMake](https://img.shields.io/badge/CMake-3.23%2B-064F8C.svg?logo=cmake)
![License](https://img.shields.io/github/license/saintSour/BitTorrentClient)


---

## What's Inside

* **Bencode Parser:** Decodes `.torrent` metadata of arbitrary nesting depth. Keeps track of the raw `info` dictionary byte slice so the `info_hash` can be computed directly without re-encoding.
* **Tracker Client:** Supports both HTTP/HTTPS and UDP trackers (BEP 3, BEP 15) with multi-tier `announce-list` deduplication.
* **Peer Wire Protocol:** Handles peer handshakes, bitfield exchanges, and pipelined piece downloads asynchronously using `Boost.Asio` and C++20 coroutines (`co_await`).
* **Storage & Verification:** Checks each downloaded piece against its SHA-1 hash via OpenSSL and maps piece offsets across multi-file torrent boundaries.
* **Tests & CI:** Covered by GoogleTest unit tests and local TCP integration tests, running under `ASan` and `UBSan` on GitHub Actions.

---

## Project Structure

```text
├── .github/workflows/ # GitHub Actions CI pipeline
├── include/           # Core library headers (torrent_core)
├── src/               # Implementation of Bencode, trackers, peer sessions, storage, and CLI
├── tests/             # Unit and integration tests (GoogleTest)
├── CMakeLists.txt     # CMake build configuration
├── CMakePresets.json  # Standardized build presets (debug, debug-asan, release)
└── vcpkg.json         # Dependency manifest
```

---

## Getting Started

### Prerequisites

* A **C++20**-compliant compiler (GCC 11+, Clang 14+, or MSVC 2022)
* **CMake 3.23+** and **Ninja**
* **vcpkg** with the `VCPKG_ROOT` environment variable set

### Build (Release)

```bash
cmake --preset release
cmake --build --preset release
```

### Run Tests (Debug + ASan/UBSan)

```bash
cmake --preset debug-asan
cmake --build --preset debug-asan
ctest --preset debug-asan
```

### Usage

```bash
./build/release/mytorrent path/to/file.torrent
```

---

## License

This project is licensed under the terms of the [LICENSE](LICENSE) file.
