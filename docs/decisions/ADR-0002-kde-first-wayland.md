# ADR-0002 — KDE Plasma Wayland as the first backend

- Status: accepted for investigation and the MVP
- Date: 2026-11-26

## Context

The app needs to activate saved workspace contexts and, later on, restore window layouts. Wayland does not provide a universal API for external apps to control arbitrary windows.

## Decision

Start with KDE Plasma 6/Wayland and integrate through documented KWin mechanisms. The core must not depend directly on KWin types.

## Consequences

- We can validate a real workflow in one specific environment before generalizing.
- The first version must not claim full support for GNOME, Sway, or Hyprland.
- Each backend must report its capabilities and limitations.
- The core still works for saving contexts and launching apps even when window management is not supported.
