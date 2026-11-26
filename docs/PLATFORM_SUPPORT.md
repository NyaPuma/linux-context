# Suporte de plataformas Linux

## Estratégia

Linux é a única plataforma-alvo, mas não existe uma API universal de gestão de janelas Wayland. A aplicação deve ter um core independente e adaptadores específicos.

| Ambiente | Prioridade | Abordagem | Estado |
|---|---:|---|---|
| KDE Plasma 6 / Wayland | 1 | KWin Script + D-Bus + KDE Frameworks | Em investigação; não implementado |
| KDE Plasma / X11 | 2 | APIs KDE/X11 existentes, se justificadas | Não implementado |
| GNOME / Wayland | 3 | Extensão GNOME e APIs/portais suportados | Não implementado |
| Sway | 4 | IPC do Sway | Não implementado |
| Hyprland | 4 | IPC/socket do Hyprland | Não implementado |
| Outros wlroots | 5 | Só quando existir interface suportável | Não implementado |

## Interface de backend

Uma interface conceptual futura:

```cpp
enum class Capability {
    EnumerateWindows,
    MoveResizeWindows,
    SwitchVirtualDesktop,
    MoveWindowBetweenDesktops,
    IdentifyDisplays
};

class WindowManagerBackend {
public:
    virtual ~WindowManagerBackend() = default;
    virtual QString backendId() const = 0;
    virtual QSet<Capability> capabilities() const = 0;
    // As operações concretas devem ser assíncronas e devolver resultados tipados.
};
```

Não implementar já esta interface sem validar os casos reais. O desenho final deve incluir resultados como sucesso, capacidade não suportada, permissão necessária, janela desaparecida e timeout.

## Wayland

Não assumir que a aplicação consegue enumerar ou posicionar janelas de outras aplicações de forma arbitrária. A política de segurança do compositor é intencional. Utilizar os mecanismos documentados do compositor e dos XDG Desktop Portals.

## KDE Plasma

O KWin dispõe de scripting API para manipulação de janelas. A aplicação deve usar um script pequeno, versionado, instalado ao nível do utilizador e com uma interface controlada. O script deve validar os pedidos e devolver resultados; não deve executar comandos externos arbitrários.

## GNOME e wlroots

Cada adaptador deve passar por uma fase de investigação e prova de conceito. Não adicionar suporte nominal apenas porque o compositor expõe algum IPC: demonstrar os casos de uso definidos no produto e publicar uma matriz de compatibilidade por versão.
