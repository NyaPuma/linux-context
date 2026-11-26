# Lista de verificação para uma versão pública

## Produto
- [ ] Nome e identificador reverse-DNS verificados.
- [ ] Âmbito e limitações de suporte descritos.
- [ ] Funcionalidades anunciadas correspondem a código existente.
- [ ] Guia de migração e notas da versão preparados.

## Qualidade
- [ ] Build limpo em Debug e Release.
- [ ] CTest e testes QML aprovados.
- [ ] Testes na versão mínima e versão actual de Plasma suportadas.
- [ ] Testes em Wayland e XWayland.
- [ ] Validação de importação/exportação e actualização da base de dados.
- [ ] Análise estática e revisão das dependências.
- [ ] Nenhum erro crítico nos logs.

## Segurança e privacidade
- [ ] Auditoria de caminhos, argumentos e processos lançados.
- [ ] Nenhum comando shell construído com dados do utilizador.
- [ ] Nenhuma elevação de privilégios desnecessária.
- [ ] Nenhum endpoint remoto ou telemetria obrigatória.
- [ ] Plugins e extensões apresentam origem e capacidades.

## Distribuição
- [ ] Metadados AppStream e ícone instalados.
- [ ] Pacote Flatpak verificado, se fizer parte da release.
- [ ] Pacotes nativos testados em distribuições suportadas.
- [ ] Checksums e assinatura dos artefactos publicados.
- [ ] Licenças de dependências verificadas.
