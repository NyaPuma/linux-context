# Lista de verificação para uma versão pública

Estado em 2026-11-26 (versão `0.1.0`, branch `feature/docs-implementation`). Só está marcado o
que tem código, teste ou evidência real neste repositório. Itens em aberto mantêm-se por fazer.

## Produto

- [ ] Nome e identificador reverse-DNS verificados. O ID `org.linuxcontext.LinuxContext` e o domínio em `src/main.cpp` são provisórios; confirmar domínio/marca antes de publicar.
- [x] Âmbito e limitações de suporte descritos em `docs/ROADMAP.md`, `docs/PLATFORM_SUPPORT.md` e `docs/capability-matrix.md`.
- [x] Funcionalidades anunciadas correspondem a código existente: o README e a roadmap foram actualizados para não anunciar suporte não validado.
- [ ] Guia de migração e notas da versão preparados. O metainfo tem uma descrição curta de 0.1.0; falta documento de release/migração.

## Qualidade

- [ ] Build limpo em Debug e Release. Apenas o preset `dev` (Debug) foi executado nesta fase; o preset `release` não foi verificado.
- [x] CTest aprovados (11/11 em `ctest --preset dev --output-on-failure`); QML verificado em sessão Wayland real, sem suíte QML automatizada.
- [ ] Testes na versão mínima e versão actual de Plasma suportadas. Só KWin 6.8.3 / Plasma actual foi exercitado.
- [ ] Testes em Wayland e XWayland. Só Wayland nativo foi testado; XWayland serve apenas como comparação, nunca como base de conclusão.
- [x] Validação de importação/exportação e actualização da base de dados: testes do serializador e das migrações, exportação exercitada em sessão real. Sem upgrade a partir de uma versão já publicada (0.1.0 é a primeira).
- [ ] Análise estática e revisão das dependências. `clang-tidy` está configurado no CI; não foi executado localmente nesta fase e a revisão formal de licenças/dependências não foi feita.
- [ ] Nenhum erro crítico nos logs. Verificado informalmente nas fases de UI/backend; não repetido como verificação sistemática nesta fase.

## Segurança e privacidade

- [x] Auditoria de caminhos, argumentos e processos lançados — `docs/SECURITY_AUDIT.md`, secções 1 e 2.
- [x] Nenhum comando shell construído com dados do utilizador — `QProcess::start(programa, argumentos)`; sem `sh -c` no código.
- [x] Nenhuma elevação de privilégios desnecessária — funções normais correm como utilizador; o script KWin é instalado em `$XDG_DATA_HOME`.
- [x] Nenhum endpoint remoto ou telemetria obrigatória — sem chamadas de rede no código.
- [x] Plugins e extensões apresentam origem e capacidades — página **Plugins** mostra manifesto, autor e capacidades; confiança explícita.

## Distribuição

- [x] Metadados AppStream e ícone instalados — `appstreamcli validate --no-net` sem erros/avisos; `desktop-file-validate` limpo; instalação ligada no CMake e verificada em prefixo temporário.
- [ ] Pacote Flatpak verificado. O manifesto em `flatpak/` é um esqueleto; `flatpak-builder` não está disponível e nenhum build foi executado.
- [ ] Pacotes nativos testados em distribuições suportadas. Apenas Arch/CachyOS (Qt 6.12.1, KF6 6.32) foi usado.
- [ ] Checksums e assinatura dos artefactos publicados. Nenhum artefacto publicado até agora.
- [ ] Licenças de dependências verificadas. `LICENSE` e `NOTICE.md` existem; auditoria de licenses de terceiros por fazer.
