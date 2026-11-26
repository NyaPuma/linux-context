# Arquitectura

## 1. Direcção

Adoptar uma arquitectura modular em camadas, sem criar um sistema de microserviços. É uma aplicação desktop local; a comunicação entre módulos deve ser simples e observável.

```text
┌──────────────────────────────────────────────────────────┐
│                    UI — Qt Quick / Kirigami               │
│          Pages · Dialogs · Views · Theme · Shortcuts       │
└───────────────────────────┬──────────────────────────────┘
                            │ QAbstractItemModel / invokables
┌───────────────────────────▼──────────────────────────────┐
│                    Application Services                   │
│       WorkspaceService · ActivationService · Importer     │
└──────────────┬───────────────────────────────┬─────────────┘
               │                               │
┌──────────────▼─────────────┐   ┌─────────────▼─────────────┐
│        Domain Model        │   │       Port Interfaces     │
│ Workspace · Action · Layout│   │ Launch · Window · Display │
└────────────────────────────┘   └─────────────┬─────────────┘
                                               │
                                ┌──────────────▼─────────────┐
                                │       Infrastructure       │
                                │ SQLite · D-Bus · KWin      │
                                │ XDG Desktop · Portals      │
                                └────────────────────────────┘
```

## 2. Camadas

### Domain

Entidades e regras independentes de Qt Widgets/QML, D-Bus e SQLite. Exemplos futuros: `Workspace`, `LaunchEntry`, `WindowLayout`, `Automation`, `ActionDefinition`.

### Application

Coordena casos de utilização. Um `WorkspaceActivationService`, por exemplo, valida o contexto, calcula o plano de execução, pede confirmação quando necessário e executa acções através de interfaces.

### Ports / interfaces

Contratos como `ApplicationLauncher`, `WindowManagerBackend`, `VirtualDesktopBackend` e `DisplayBackend`. Não devolver classes específicas de KWin ou GNOME através destas interfaces.

### Infrastructure

Implementações concretas: SQLite, descoberta de aplicações `.desktop`, D-Bus, KWin Script, XDG Desktop Portal e integrações futuras.

### Presentation

Modelos Qt e propriedades apresentadas ao QML. Não deve conter SQL, comandos de sistema ou regras centrais de activação.

## 3. Persistência

- SQLite é a fonte de verdade local.
- Usar migrações versionadas; não alterar tabelas existentes sem migração.
- Preferir transacções para importação e operações compostas.
- Guardar datas em UTC, em formato ISO 8601.
- Usar identificadores estáveis UUID.
- Separar dados de utilizador, preferências e estado transitório.
- Preferências globais futuras podem usar KConfig; os contextos e as relações entre entidades ficam em SQLite.

## 4. Integração com o ambiente gráfico

A integração deve ser feita por adaptadores. A aplicação identifica sessão, compositor, versão e capacidades disponíveis. Para o MVP, implementar primeiro KDE Plasma 6/Wayland.

O controlo de janelas deve ser mediado pelo KWin, por exemplo através de um KWin Script versionado e de uma interface D-Bus controlada. O processo principal não deve tentar contornar as restrições de Wayland.

Cada backend declara capacidades como:

- listar janelas visíveis;
- obter identificadores e metadados de janela;
- mover/redimensionar janelas;
- alternar área de trabalho virtual;
- mover uma janela entre áreas de trabalho;
- identificar e direccionar monitores;
- detectar mudanças de sessão.

A ausência de uma capacidade deve produzir um estado explícito (`Unsupported`, `Unavailable`, `PermissionRequired` ou `Failed`) e nunca um sucesso simulado.

## 5. Execução de aplicações

Representar um lançamento como dados estruturados:

```json
{
  "desktopId": "org.kde.konsole.desktop",
  "arguments": ["--workdir", "/home/user/Projects/example"],
  "workingDirectory": "/home/user/Projects/example"
}
```

Resolver aplicações através de ficheiros `.desktop` e usar `QProcess` com executável e argumentos separados. Não concatenar argumentos numa linha de shell nem executar `sh -c`.

## 6. Plugins

O sistema de plugins deve ser acrescentado apenas depois de estabilizar os contratos internos. Preferir uma API versionada, metadados declarativos e permissões explícitas. Plugins nativos são código executável com os privilégios do utilizador: devem ser tratados como software de confiança, não como scripts inofensivos.

## 7. Concorrência

- A thread GUI nunca espera por processos, I/O de disco prolongado ou operações D-Bus lentas.
- Serviços de activação comunicam progresso e resultados.
- Operações de base de dados são curtas e transaccionais.
- Cancelamento e timeout fazem parte dos contratos das operações demoradas.

## 8. Estado do código incluído

A base fornecida contém Domain mínimo (`Workspace`), `Database` com migrações versionadas (SQLite) e modelo de apresentação. O `Database` aplica migrações pendentes em transacção (`schema_migrations`) e o `Workspace` mantém-se alargado com `iconName`, `accentColor`, `tags`, `favorite`, `archived`, `sortOrder` e `updatedAt`. A camada Application e os backends de desktop ainda não foram implementados. Mantém essa separação quando os acrescentares; não coloques a lógica futura de activação dentro do modelo QML.
