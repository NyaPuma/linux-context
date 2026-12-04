# ADR-0003 — Local storage and privacy

- Status: accepted
- Date: 2026-11-26

## Decision

Store contexts in a SQLite database in the user's data location. Do not add remote sync or mandatory telemetry.

## Consequences

- The app works offline.
- Backups and sharing are handled through explicit export/import.
- Migrations and compatibility of the exported format become project responsibilities.
