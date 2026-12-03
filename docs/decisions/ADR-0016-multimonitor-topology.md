# ADR-0016: Topologia multi-monitor completa para perfis de disposição

- **Estado:** aceite
- **Data:** 2026-12-03
- **Fase:** 16

## Contexto

Os perfis de disposição representavam um único ecrã (campos escalares legados). A Fase 16 precisava de representar topologias multi-monitor completas, com compatibilidade estrita e restauro seguro, sem promover Sway/Hyprland.

## Decisão

- **Contrato de domínio:** `DisplaySnapshot` e `LayoutProfile.displays` são a fonte de verdade para novos perfis. Campos escalares legados mantêm-se para leitura/migração.
- **Protocolo KWin:** bump atómico para `org.linuxcontext.kwin.v3` (versão 3). `listDisplays` inclui `x`, `y`, `hasLogicalOrigin`. Versões anteriores rejeitadas sem degrade silencioso.
- **Persistência:** migração SQLite 8 adiciona `layout_profiles.displays TEXT NOT NULL DEFAULT '[]'` e converte linhas legadas na mesma transacção, sem inventar serial/origem (`hasLogicalOrigin=false`, origem 0,0).
- **Serialização:** `schemaVersion` 5; import aceita 1–5 e rejeita 6+. `displays` usa chaves canónicas exactas; validação fail-closed.
- **Compatibilidade:** topologia exacta (saída extra incompatível), matching 1-para-1, serial guardado autoritário sem fallback por nome quando há serial; resolução/escala por monitor; razões accionáveis. Inventário/topologia ambígua/incompleta => incompatível.
- **Captura:** inventário A/B consistente, todos os monitores activos incluídos, persistência transaccional layout+perfil; falha => nada persistido.
- **Restauro:** zero movimentos antes de validação completa. Delta `actualOrigin - savedOrigin` só quando origem conhecida em ambos os lados; perfis legados sem origem mantêm coordenadas absolutas. Selecção automática segura (1 compatível; múltiplos só default único; ambíguo/nenhum não escolhe).
- **A1:** Sway/Hyprland permanecem sem capacidades anunciadas em produção.

## Consequências

- Topologia multi-monitor passa a ser representada e validada de forma explícita (`unit-tested`).
- Validação física com 2+ monitores/escala mista/`outputSerial` real permanece `unverified` até evidência em hardware real.
- Contratos KWin/schema/DB mudam de forma versionada e fail-closed.
