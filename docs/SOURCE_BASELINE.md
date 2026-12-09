# CT source baseline and provenance

Date: 2026-11-16

## Primary source line

- Repository: `igor365days/ESP32-Cloud-Compiler`
- Branch: `dev/ct-transition-v0.1`
- Inspected branch head: `395a975c387ec651c664f3279f530ae70b566544`
- Active transition sketch: `projects/ct_transition_v0_1/ct_transition_v0_1.ino`
- Transition sketch blob: `c170fe9b73a3b34548a1cb224253b60ad1bce024`
- Predecessor: `Common_v0_42_WIFI.ino`
- Predecessor blob: `9699856ec1b75a6c410888cb5d0c2e66ca2b907a`

The transition sketch is the current functional baseline. It is not equivalent to the initial v0.42 copy: subsequent commits implemented and tested CT lifecycle/runtime changes and additional platform fixes.

## Files imported into this clean repository

The active transition sketch, lifecycle/runtime helper headers, native lifecycle tests, transition contract, implementation plan, runtime design, lifecycle test matrix, project master, v0.42 resource/Wi-Fi/HTTP audit documents and the two transition CI workflows were copied from the exact branch above.

The original v0.42 sketch is retained under `SOURCE_BASELINES/` as a read-only predecessor reference.

## BLE reference source

The only currently authorized historical BLE reference is:

| Role | Source filename | SHA-256 |
|---|---|---|
| BLE/Wi-Fi reference | `Common_v0.33_BLE_WIFI.ino` | `e77289fcbb206bae16ebdfafeed26f150208235281b3f810dff3d48e6c378bbe` |

This file is a reference source only. It must not be compiled into the active CT firmware or used to infer an unapproved lifecycle. Before BLE porting, inspect this exact source and establish the protocol details, UUIDs, commands, startup policy, reconnect behavior and resource use. Port only the compatible BLE mechanism into the single CT transition line.

The separate `Common_v0_33_BLE_ScalePrinter_v0_8.ino` is an application-specific derivative and is not the COMMON BLE baseline.

## Explicit source exclusions

The v0.38 and v0.41 BT/Wi-Fi files are fully excluded from the current source set. Do not inspect, cite, compare against, derive behavior from, or port code from them unless the user explicitly changes this decision.

- `ct-platform-v0.2.0` is not a source baseline.
- The former CT-Modular SmokeTest/Core/Network implementation is not retained.
- No former CT-Modular build profiles, validators, docs, decisions or migration notes are carried forward.
- No second development branch or alternate architecture is created.

## Starting state

This repository is a clean source reset, not yet a completed modular extraction. The transition sketch remains the functional reference until each subsystem has been extracted and verified.
