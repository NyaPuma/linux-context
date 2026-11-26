# ADR-0003 — Armazenamento local e privacidade

- Estado: aceite
- Data: 2026-11-26

## Decisão

Guardar contextos numa base SQLite na localização de dados do utilizador. Não introduzir sincronização remota nem telemetria obrigatória.

## Consequências

- A aplicação funciona offline.
- Backups e partilha são implementados através de exportação/importação explícita.
- Migrações e compatibilidade do formato exportado passam a ser responsabilidades do projecto.
