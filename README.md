# smoke-edge-daemon

Compact C11/C++17 request framing, bundle staging, and metadata cache daemon (`smoke_server`).
Reads line- and frame-oriented commands from an inherited socket descriptor and dispatches
archive, codec, session, and cache operations.

## Build

Requires CMake 3.20+ and a C11/C++17 toolchain (Clang or GCC) with POSIX threads:

```sh
cmake -S . -B build && cmake --build build -j8
```

Vendored static libraries (`zlib`, `bzip2`, `lz4`, `cJSON`) live under `third_party/` so builds
succeed offline without external package fetches.

## License

MIT; see `LICENSE`. Third-party code under `third_party/` retains its upstream licenses.
