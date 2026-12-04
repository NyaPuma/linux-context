# ADR-0017 — Fallback de identidade por `resourceClass` quando `desktopFileName` falta

- Estado: aceite
- Data: 2026-12-03
- Relacionado: ADR-0004, ADR-0006, ADR-0007, ADR-0008,
  `src/application/window_matcher.cpp`,
  `src/application/activation_service.cpp`,
  `src/application/window_startup_tracker.cpp`,
  `docs/capability-matrix.md`, `docs/TESTING.md`

## Contexto

A recuperação persistente de janelas depende de metadados estáveis do KWin 6. Em alguns
clientes — tipicamente GTK, XWayland ou aplicações com metadados incompletos — o
`desktopFileName` pode estar ausente ou inutilizável. O matcher anterior (`ADR-0006`) só
considerava identidade de aplicação quando `desktopFileName` era igual nos dois lados, pelo que
selectores sem `desktopFileName` ou janelas sem esse campo caíam em `no-candidate`/falsos
`missing-application`, mesmo quando `resourceClass` e outros sinais fortes permitiam uma
correspondência segura.

Era necessário recuperar estes casos sem enfraquecer as garantias de segurança: sem movimento para
identidade fraca/provável/ambígua, sem identidade persistente por PID/sessão/internalId/endereço/
ordem de lançamento, e sem criar um matcher paralelo.

## Decisão

### 1. Identidade de aplicação central

`WindowMatcher` passa a usar uma noção central de identidade de aplicação, reutilizada por
`score()`, detecção de aplicação presente (`appPresentByRule`) e agrupamento de ordinais:

- `desktopFileName` igual e não vazio em ambos os lados: mesma aplicação.
- Ambos os `desktopFileName` conhecidos e diferentes: **conflito**; não há fallback, mesmo que
  `resourceClass` coincida.
- Pelo menos um dos lados sem `desktopFileName` utilizável: fallback por `resourceClass` igual e
  não vazio.

### 2. Sinais fortes e limites

Os casos `High` existentes continuam a ser os únicos caminhos de movimento forte, avaliados sobre a
identidade de aplicação acima:

- **Caso A / `identity-triple`:** mesma aplicação + `windowRole` + (`resourceClass` ou
  `resourceName`).
- **Caso B / `app-normalized-title`:** mesma aplicação + `normalizedTitle` exacto. A atribuição
  global um-para-um do matcher continua a falhar fechada quando não há óptimo único.

Nunca são promovidos a `High`: `resourceClass` isolada, `resourceName` isolada, `titleKey`,
`ordinal`, PID/sessão/internalId/endereço/ordem de lançamento. `Weak`/`Probable` continuam a não
autorizar movimento. A atribuição global Exact/High mantém-se fail-closed (ADR-0007).

### 2.1. Precedência e limites de `UserMatchRule`

A política de identidade de aplicação aplica-se **antes** de qualquer promoção por
`UserMatchRule`. A regra continua a exigir igualdade exacta nos seus campos preenchidos e só
produz aresta `High` quando existe identidade de aplicação válida entre o selector e a janela
(`sameAppIdentity`) e um único candidato. Conflito de `desktopFileName` conhecido entre selector e
janela bloqueia a promoção por regra do utilizador. A regra não altera a precedência de
`legacyWindowId` (ADR-0007).

**Defeito encontrado na Fase 17.1 (auditoria):** a promoção por `UserMatchRule` podia ignorar o
conflito de `desktopFileName` entre selector e janela, gerando `High` indevido. **Correcção:**
`WindowMatcher::match()` filtra candidatos de regra por `sameAppIdentity` antes de os considerar.
Cobertura: `tst_window_matcher` (`userRuleBlockedByDesktopFileNameConflict`,
`userRuleWithContradictoryIdentityDoesNotPromote`, `userRuleConflictDoesNotEnterGlobalGraph`) e
`tst_activation_service` (`conflictingDesktopFileNameNeverMovedEvenWithUserRule`).

### 3. Ordinais e presença de aplicação

Os ordinais são calculados por grupo de `desktopFileName` e por grupo de `resourceClass`; o score
usa o grupo coerente com a identidade aplicada (desktopFileName ou fallback por classe). Isto evita
falsos `missing-application` e grupos ordinais errados quando não há `desktopFileName`.

### 4. Diagnósticos

`ActivationService` e `WindowStartupTracker` passam a reportar a identidade de aplicação por
`desktopFileName`, ou por `resourceClass` quando o `desktopFileName` está ausente. O motivo
`missing-application` mantém-se, mas só é emitido quando o selector tem identidade de aplicação
utilizável (`desktopFileName` ou `resourceClass`).

### 5. Persistência e compatibilidade

Não foi necessária migração SQLite nem alteração de versão do esquema de exportação/importação: os
campos `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `normalizedTitle` e
`titleKey` já são persistidos em `WindowSelector`/JSON. O script KWin já expõe estes campos.

## Evidência

- `unit-tested`: `tst_window_matcher` cobre fallback Case A/B, ambos os sentidos quando um lado não
  tem `desktopFileName`, ausência de `resourceClass`, classe isolada, presença de aplicação sem
  falso `missing-application`, ambiguidade fail-closed, e a regra de precedência de
  `UserMatchRule` (incluindo o defeito de conflito desktopFileName). `tst_activation_service` cobre
  ciclo de restauro com identidade alternativa por `resourceClass`, bloqueio de movimento com
  conflito desktopFileName mesmo com `UserMatchRule` coincidente, e diagnóstico por `resourceClass`.
  `tst_window_startup_tracker` cobre janela tardia sem `desktopFileName`, ambiguidade de identidade
  alternativa e conflito desktopFileName sem resolução.
- `actual compositor verification`: não obtida para um caso real GTK/XWayland sem `desktopFileName`;
  o script KWin foi inspecionado e continua a reportar
  `desktopFileName/resourceClass/resourceName/windowRole`.
- `unverified`: recuperação real em sessão KWin Wayland com janela GTK/XWayland sem
  `desktopFileName` utilizável. Motivo concreto: nesta sessão não foi identificada/automatizada uma
  janela de teste adequada com `desktopFileName` ausente sem instalar aplicações ou alterar o
  sistema.

## Consequências

- Melhora a recuperação de janelas cujo `desktopFileName` falta, mantendo o contrato fail-closed.
- Não altera o formato persistido nem o esquema de exportação.
- Casos reais GTK/XWayland sem `desktopFileName` permanecem `unverified` até validação em
  compositor real com evidência capturada.
