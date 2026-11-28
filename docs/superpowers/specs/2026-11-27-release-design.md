# Design — Fase 8: lançamento

- Data: 2026-11-28
- Estado: aceite (utilizador delegou decisões; "vamos a fase 8")
- Relacionado: ROADMAP Fase 8, RELEASE_CHECKLIST, ADR-0001..0011

## Intenção

Preparar o projecto para uma versão pública sem exagerar o que foi verificado. Esta máquina
não tem `flatpak-builder`, não corre GitHub Actions localmente, não tem chave de assinatura
decidida e apenas validou Arch/CachyOS com Plasma Wayland. Esses itens ficam documentados como
bloqueios, não como sucesso.

## Objectivos

- Teste de upgrade completo v1→v6 com dados reais e rollback em corrupção.
- Guia de utilizador, notas de versão e guia de migração/compatibilidade.
- Auditoria de dependências e licenças com evidência do ambiente.
- Política de suporte, canal de bugs (GitHub Issues) e processo de release (build, tag, checksums, assinatura).
- Checklist actualizado apenas com itens verificados.

## Não objectivos

- Declarar suporte a GNOME/Sway/Hyprland sem POC real (Fase 7).
- Gerar artefactos assinados sem chave/credenciais do utilizador.
- Instalar Flatpak/CI localmente com sudo.
- Mudar o número de versão sem decisão explícita: mantém-se `0.1.0` como **pré-visualização técnica**.

## Abordagens

| Opção | Decisão |
|---|---|
| Documentar e testar localmente o que é possível; registar bloqueios | **Escolhida** |
| Instalar ferramentas com sudo para "completar" checklist | Rejeitado — viola regra do projecto |
| Marcar tudo como concluído por intenção | Rejeitado — falsidade |

## Decisões

1. **Upgrade/recovery:** DECISÃO — acrescentar slots ao target existente `schema-migrations` (sem novo alvo; QA mantém-se 21/21). Primeiro caso cria BD v1 com dados representativos construídos no teste (não existe BD publicada), aplica migrações até v6 e verifica workspaces/layouts/automações/perfis/regras preservados. Segundo caso semea uma linha de layout corrompida num BD com versões 1–3 registadas (como o teste de rollback existente) e confirma rollback/erro explícito.
2. **Documentação:** `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`, `docs/SUPPORT_POLICY.md`, `docs/RELEASE_PROCESS.md` e `docs/DEPENDENCIES.md`.
3. **Dependências:** DECISÃO — registar a saída REAL de `pacman -Qi` para cada pacote (ex.: `qt6-base`: GPL-3.0-only/LGPL-3.0-only/LicenseRef-Qt-Commercial/Qt-GPL-exception-1.0; `kirigami` e `kglobalaccel`: LGPL-2.0-only/LGPL-3.0-only), sem reproduzir a afirmação genérica "GPL para Qt/KF6". Projecto é MIT. Se um pacote não estiver instalado, marcar `unverified`. Executado na Task 2: os 16 pacotes estavam instalados e a revisão das licenças de terceiros passou a ter evidência em `docs/DEPENDENCIES.md` e no checklist; `qtpaths6` não existe nesta máquina e foi marcado `unverified`. Redistribuição de dependências continua fora do âmbito.
4. **Suporte:** DECISÃO — Plasma 6/Wayland validado; X11/GNOME/wlroots `por validar`; canal de bugs = GitHub Issues do repositório público (`https://github.com/NyaPuma/linux-context/issues`, derivado do remote real); sem telemetria e sem exigir conta. Identidade (`org.linuxcontext.LinuxContext`, domínio `linuxcontext.org`) permanece **provisória/bloqueada** até confirmação de domínio/marca — não é "resolvida" nesta fase.
5. **Processo de release:** comandos reproduzíveis (`cmake --preset release`, `ctest`, `appstreamcli`, `git tag -s`, `sha256sum`); assinatura documentada mas não executada sem chave.
6. **Checklist:** cada item recebe estado verificado/bloqueado com comando ou razão factual.

## Verificação

Dev/release 21/21, clang-format/tidy/clazy/qmllint/validadores, novo teste de upgrade, guias validados por leitura; Flatpak/CI/assinatura/outras distros permanecem `unverified` com razão explícita.
