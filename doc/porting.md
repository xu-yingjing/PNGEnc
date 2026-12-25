# Porting

The library keeps no CRC table and has no configuration header. One link-time function supplies the CRC-32 update used for every PNG chunk:

```c
uint32_t pngenc_port_crc32_update(uint32_t crc, const void *data, size_t len);
```

The declaration is in `src/pngenc_port.h`. The application must compile and link an implementation alongside `src/pngenc.c`; `examples/pngenc_demo.c` contains a reference bitwise implementation.

## CRC contract

- The algorithm is CRC-32/ISO-HDLC (the PNG and zlib CRC), reflected with polynomial `0xEDB88320U`.
- `crc` is the raw shift-register state. The library initializes it to `0xFFFFFFFFU` before the first chunk and applies the final `^ 0xFFFFFFFFU` itself.
- Update the supplied state with all `len` bytes and return the new raw state. Do not apply the initial value or final XOR inside the port.
- `len` may be zero; return `crc` unchanged in that case. The library never passes a NULL `data` pointer with a non-zero `len`.
- The function is synchronous, has no error status and must not call back into PNGEnc. It may use a `const` lookup table; writable static data, dynamic allocation, OS calls and floating point are not needed.
- The library performs no locking. One `pngenc_t` handle must not be shared between concurrent encodes; independent handles may call the port concurrently if the port itself is reentrant.

## Integration

1. Add `src/` to the include path that compiles `src/pngenc.c` and the port implementation.
2. Implement `pngenc_port_crc32_update()` in an application-owned source file that includes `src/pngenc_port.h`.
3. Compile `src/pngenc.c` and the port implementation into the target; no initialization call is required.

An application that already has a CRC-32 implementation can make the port a direct wrapper around it, as long as the raw register-state convention above is preserved.

## Verification

`sh build.sh` compiles the library and the demo with every warning enabled. The demo defines the reference port, so it also shows the minimum symbol a target link needs.
