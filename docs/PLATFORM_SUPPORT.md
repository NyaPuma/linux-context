# Suporte de plataformas Linux

## Estratégia

Linux é a única plataforma-alvo, mas não existe uma API universal de gestão de janelas Wayland. A aplicação deve ter um core independente e adaptadores específicos.

| Ambiente | Prioridade | Abordagem | Estado |
|---|---:|---|---|
| KDE Plasma 6 / Wayland | 1 | KWin Script + protocolo `org.linuxcontext.kwin.v1` + D-Bus de sessão | Backend implementado; capacidades reais em `docs/capability-matrix.md` |
| KDE Plasma / X11 | 2 | APIs KDE/X11 existentes, se justificadas | Não implementado |
| GNOME / Wayland | 3 | Extensão GNOME e APIs/portais suportados | Não implementado |
| Sway | 4 | IPC do Sway | Não implementado |
| Hyprland | 4 | IPC/socket do Hyprland | Não implementado |
| Outros wlroots | 5 | Só quando existir interface suportável | Não implementado |

## Interface de backend

A interface está implementada em `src/domain/ports/window_manager_backend.h` (sem tipos KWin):

```cpp
enum class Capability {
    EnumerateWindows, MoveResizeWindows, SwitchVirtualDesktop,
    MoveWindowBetweenDesktops, IdentifyDisplays
};
enum class CapabilityStatus { Supported, Unsupported, Unavailable, PermissionRequired, Failed };

class WindowManagerBackend {
public:
    virtual ~WindowManagerBackend() = default;
    virtual QString backendId() const = 0;
    virtual QSet<Capability> capabilities() const = 0;
    virtual void listWindows(std::function<void(BackendResult)> callback) = 0;
    virtual void captureLayout(std::function<void(BackendResult)> callback) = 0;
    virtual void restoreLayout(const WindowLayout&,
                               std::function<void(BackendResult)> callback) = 0;
};
```

`BackendResult` contém `status`, `message` e janelas. Capacidade ausente, versão incorrecta,
janela desaparecida, janela não movível e timeout são explícitos; nunca se simula sucesso.
O contrato e a decisão estão em `docs/decisions/ADR-0004-window-backend.md`.

## Wayland

Não assumir que a aplicação consegue enumerar ou posicionar janelas de outras aplicações de forma arbitrária. A política de segurança do compositor é intencional. Utilizar os mecanismos documentados do compositor e dos XDG Desktop Portals.

## KDE Plasma

O KWin dispõe de scripting API para manipulação de janelas. O backend usa um script pequeno, versionado (`org.linuxcontext.kwin.v1`), instalado ao nível do utilizador em `$XDG_DATA_HOME/kwin/scripts/linux-context/` e carregado por `org.kde.kwin.Scripting`. O script valida `protocol`, `version`, `id` e payloads, usa apenas `callDBus` e a API documentada, e não executa comandos externos. A aplicação expõe o agente D-Bus apenas no barramento de sessão. Ver `docs/capability-matrix.md` para o que foi realmente verificado.

## GNOME e wlroots

Cada adaptador deve passar por uma fase de investigação e prova de conceito. Não adicionar suporte nominal apenas porque o compositor expõe algum IPC: demonstrar os casos de uso definidos no produto e publicar uma matriz de compatibilidade por versão.
