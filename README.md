# mon-jeu-baremetal

A standalone game that boots from UEFI firmware, without any third-party
operating system (neither Windows nor Linux), and manages the hardware it
needs itself.

## Architecture

- `src/api/`: the contract, the only interface seen by the shell and by games.
- `src/boot/`: entry point and startup.
- `src/firmware/uefi/`: implementation of the API using UEFI services.
- `src/baremetal/`: implementation of the API without firmware, with our own drivers.
- `src/shell/`: application and text rendering.

## Build

Requires GCC and binutils (WSL or Linux):

    make                        # PLATFORM=uefi by default
    make PLATFORM=baremetal     # once the bare-metal layer exists
    make run                    # runs QEMU + OVMF with a virtual USB keyboard

## Current step

**Step 0**: screen (GOP) and keyboard (ConIn). Success criterion: what you type appears on screen.
