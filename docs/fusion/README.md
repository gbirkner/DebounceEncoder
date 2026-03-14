# Fusion Graphics Export Guide

This folder is for exported Autodesk Fusion graphics used by `docs/PROJECT_DOCUMENTATION.md`.

## Required Files

Export or capture images with these exact names:

- `schematic.png`
- `pcb-top.png`
- `pcb-bottom.png`
- `3d-isometric.png`

If the filenames match exactly, the images render automatically in the documentation.

## Recommended Export Settings

- Format: `PNG`
- Width: 1800 to 2600 px
- Background: light neutral background for print/readability
- Include labels: yes (reference designators and key nets where useful)

## Suggested Capture Steps in Fusion

1. Open Electronics Schematic and export/capture full schematic as `schematic.png`.
2. Open PCB 2D view and export top copper/component side as `pcb-top.png`.
3. Flip to bottom side and export as `pcb-bottom.png`.
4. Open 3D PCB view and capture an isometric angle as `3d-isometric.png`.

## Optional Additional Images

You can add extra figures (for example: exploded view, dimensioned board, silkscreen close-ups) and reference them manually in `docs/PROJECT_DOCUMENTATION.md`.
