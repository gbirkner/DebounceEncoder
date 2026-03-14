# DebounceEncoder

Debounced quadrature encoder interface firmware for `ATtiny13A`.

This repository contains the AVR firmware (`main.c`) and build system (`Makefile`) for decoding an encoder and push switch, then driving `STEP`, `DIR`, and `SW_OUT` outputs.

## Documentation

- Full project documentation: `docs/PROJECT_DOCUMENTATION.md`
- Fusion graphics export guide: `docs/fusion/README.md`

## Quick Start

```bash
make all
make flash PORT=COM3 PROGRAMMER=stk500v2
```

VS Code tasks are also available:

- `Build AVR`
- `Flash AVR`
- `Clean AVR`
