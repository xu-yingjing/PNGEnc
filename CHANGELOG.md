# Changelog

## 0.1.1

- Move CRC-32 calculation behind the link-time port function `pngenc_port_crc32_update()` declared in `src/pngenc_port.h`; the library no longer carries a CRC table. The public API in `src/pngenc.h` is unchanged, but every build now needs a linked port implementation. `examples/pngenc_demo.c` provides a reference bitwise port.
- Update `README.md`, `doc/api.md`, `doc/porting.md` and `examples/pngenc_demo.c` for the port contract and integration steps.

## 0.1.0

Initial public release. Extracted from an in-tree helper that writes an RGB565 framebuffer to a PNG carrying a zTXt metadata chunk.

- `pngenc_init()` and `pngenc_encode()` keep the in-tree contract: the caller supplies a write callback, the library allocates nothing, and the 8 KiB IDAT staging block lives inside the caller-owned handle.
- New for the standalone release: `README.md`, `doc/api.md`, `examples/pngenc_demo.c` and `build.sh`. The two files under `src/` are unchanged.
- Known gaps, by design: stored deflate blocks only (no compression), one IDAT chunk, RGB565 input only, little-endian targets only, no alpha/palette/16-bit/interlaced output, and no decoder.
