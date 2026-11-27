# ADR-0004 — Backend KWin com protocolo versionado e capacidades explícitas

- Estado: aceite
- Data: 2026-11-26
- Relacionado: ADR-0002, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`

## Contexto

O ADR-0002 escolheu KDE Plasma 6/Wayland como primeiro backend. Wayland não permite que uma
aplicação externa enumerate ou posicione janelas arbitrárias. A API documentada do KWin Scripting
oferece `callDBus` para comunicação assíncrona, mas não documenta registo de um serviço D-Bus pelo
script. Era necessário um contrato estável, sem simular sucesso quando o compositor recusa uma
operação.

## Decisão

1. Manter um port `WindowManagerBackend` no domínio, sem tipos KWin/Qt DBus: `backendId()`,
   `capabilities()`, `listWindows`, `captureLayout` e `restoreLayout`, todos assíncronos com
   `BackendResult { status, message, windows }`.
2. Usar um protocolo local versionado `org.linuxcontext.kwin.v1` (versão 1) sobre o barramento de
   sessão. A aplicação registra `org.linuxcontext.Agent` (`/linuxcontext`,
   `org.linuxcontext.Agent1`) com `NextCommand`, `PushState` e `PushResult`; o script faz polling
   com `QTimer` (KWin `ScriptTimer`) e publica resultados com `callDBus`.
3. Instalar o script por utilizador em `$XDG_DATA_HOME/kwin/scripts/linux-context/`, a partir de
   recursos incorporados no executável. Nenhuma instalação global, root ou comando externo.
4. Declarar sempre um de `Supported`, `Unsupported`, `Unavailable`, `PermissionRequired` ou
   `Failed`. Timeouts (3 s), versão incorrecta, janela desaparecida e janela não movível produzem
   `Failed`/`Unsupported` com mensagem; nunca `Supported` fingido.
5. O script usa apenas a API documentada do KWin 6 e valida `protocol`, `version`, `id` e payloads.

## Alternativas consideradas

- Usar directamente os métodos D-Bus de `org.kde.KWin` (`setCurrentDesktop`, `queryWindowInfo`):
  cobertura insuficiente para geometria/IDs estáveis e não permite mover janelas por ID.
- Expor um serviço D-Bus a partir do script: não documentado na API KWin 6; rejeitado.
- Abrir excepções Wayland/X11 ou executar comandos externos: rejeitado por política de segurança.

## Consequências

- O core permanece independente do compositor; outros backends podem implementar o mesmo port.
- O agente vive apenas no barramento de sessão do utilizador; não há acesso remoto.
- As capacidades são verificadas antes de cada operação e os resultados incluem motivos explícitos.
- No shutdown, `unloadScript` usa o mesmo caminho completo passado a `loadScript` como `pluginName`
  (o nome curto `linux-context` não identifica o script para o KWin) e o resultado é verificado com
  `isScriptLoaded`; falhas são avisadas em vez de silenciadas.
- A captura é uma aproximação: geometria da moldura, ecrã e desktop por índice, com limitações
  descritas na matriz. Mudanças de topologia/escala não são reconciliadas automaticamente.
- O suporte a GNOME/wlroots continua por implementar e não é reivindicado por este ADR.

## Verificação em sessão real

Em 2026-11-26, KWin 6.8.3 / Qt 6.12.1 em Plasma Wayland: agente registado e introspectado com
`busctl --user`, script carregado via `org.kde.kwin.Scripting`, 2 janelas reais enumeradas com IDs
`internalId`, `move` com geometria igual devolveu `ok`, `switchDesktop(0, ecrã actual)` devolveu
`ok`, e um restauro com ID inexistente devolveu `Failed` com o ID na mensagem. O script foi
descarregado e o serviço desregistrado no fim. Ver detalhes no relatório da Task 6.
