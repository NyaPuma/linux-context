# Dependências e licenças

Estado: 2026-11-28, ambiente Arch/CachyOS com Plasma 6 / Wayland.
Projecto Linux Context: **MIT** (`LICENSE`, `NOTICE.md`). Este documento regista as licenças
declaradas pelos pacotes instalados na máquina de validação; não é uma opinião legal nem uma
autorização para redistribuir dependências de terceiros.

## Como a evidência foi obtida

Comando executado para cada pacote (locale fixado para campos em inglês):

```sh
LC_ALL=C pacman -Qi <pacote>
```

`LC_ALL=C` é necessário nesta máquina: sem ele, o pacman localizado apresenta `Nome`, `Versão`
e `Licenças` em português. Apenas as linhas `Name`, `Version` e `Licenses` foram transcriptas
abaixo. Todos os 16 pacotes listados estavam instalados; **nenhum** precisou de ser marcado
como `unverified`. A versão real de Qt é a do pacote `qt6-base` (6.12.1-1.1); `qtpaths6` não
está disponível neste ambiente, pelo que `qtpaths6 --query QT_VERSION` não produziu resultado.

## Dependências instaladas e licenças declaradas

| Pacote | Versão | Licença(s) declarada(s) | Finalidade | Evidência |
|---|---|---|---|---|
| `qt6-base` | 6.12.1-1.1 | GPL-3.0-only, LGPL-3.0-only, LicenseRef-Qt-Commercial, Qt-GPL-exception-1.0 | QtCore, QtDBus, QtGui, QtNetwork, QtSql, QtTest, QtWidgets — núcleo, persistência, D-Bus e testes | `LC_ALL=C pacman -Qi qt6-base` |
| `qt6-declarative` | 6.12.1-1.1 | GPL-3.0-only, LGPL-3.0-only, LicenseRef-Qt-Commercial, Qt-GPL-exception-1.0 | QML, QtQuick, Quick Controls 2 e Quick Dialogs (interface) | `LC_ALL=C pacman -Qi qt6-declarative` |
| `qt6-tools` | 6.12.1-1.1 | GPL-3.0-only, LGPL-3.0-only, LicenseRef-Qt-Commercial, Qt-GPL-exception-1.0 | Ferramentas Qt instaladas no ambiente (`qmllint`, `qmlcachegen`), disponíveis para validação QML; o `CMakeLists.txt` não cita explicitamente este pacote | `LC_ALL=C pacman -Qi qt6-tools` |
| `kirigami` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Framework de interface QML (Kirigami) | `LC_ALL=C pacman -Qi kirigami` |
| `ki18n` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Internacionalização (`KF6::I18n`, `KF6::I18nQml`) | `LC_ALL=C pacman -Qi ki18n` |
| `kcoreaddons` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Utilitários centrais do KDE Frameworks | `LC_ALL=C pacman -Qi kcoreaddons` |
| `kiconthemes` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Temas de ícones (`KF6::IconThemes`) | `LC_ALL=C pacman -Qi kiconthemes` |
| `kconfig` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Configuração persistente (`KF6::ConfigCore`, `ConfigGui`) | `LC_ALL=C pacman -Qi kconfig` |
| `kcolorscheme` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Esquemas de cores do KDE (`KF6::ColorScheme`) | `LC_ALL=C pacman -Qi kcolorscheme` |
| `kglobalaccel` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Atalhos globais (`KF6::GlobalAccel`) | `LC_ALL=C pacman -Qi kglobalaccel` |
| `qqc2-desktop-style` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Estilo desktop para Qt Quick Controls 2 | `LC_ALL=C pacman -Qi qqc2-desktop-style` |
| `breeze` | 6.8.3-1.1 | LGPL-2.0-or-later | Tema/ícones Breeze do Plasma em runtime | `LC_ALL=C pacman -Qi breeze` |
| `extra-cmake-modules` | 6.32.0-1 | LGPL | Módulos CMake do KDE (`ECM`, `KDEInstallDirs`, `ECMFindQmlModule`) | `LC_ALL=C pacman -Qi extra-cmake-modules` |
| `cmake` | 4.5.1-1.1 | BSD-3-Clause, MIT | Sistema de configuração/build (`cmake --preset dev/release`) | `LC_ALL=C pacman -Qi cmake` |
| `ninja` | 1.13.2-3.1 | Apache-2.0 | Backend de compilação dos presets | `LC_ALL=C pacman -Qi ninja` |
| `gcc` | 16.2.1+r501+g4c5507b1d4e9-1 | GPL-3.0-or-later WITH GCC-exception-3.1, GFDL-1.3-or-later | Compilador C++20 | `LC_ALL=C pacman -Qi gcc` |

As licenças não são uniformes: os pacotes Qt são GPL-3.0-only/LGPL-3.0-only com
`Qt-GPL-exception-1.0` (e a opção comercial `LicenseRef-Qt-Commercial` consta dos metadados do
pacote), enquanto Kirigami e os KDE Frameworks listados são LGPL-2.0-only/LGPL-3.0-only.
Afirmações genéricas do tipo «GPL para Qt/KF6» são, portanto, incorrectas e não são usadas.

## Ferramentas de linha de comando (evidência adicional)

| Comando | Resultado |
|---|---|
| `cmake --version` | `cmake version 4.5.1` |
| `ninja --version` | `1.13.2` |
| `c++ --version` | `c++ (GCC) 16.2.1 20261122` |
| `qtpaths6 --query QT_VERSION` | `unverified` — `qtpaths6` não está instalado (`command -v qtpaths6` vazio) |

## Âmbito

- A revisão cobre **apenas as licenças declaradas pelos pacotes instalados nesta máquina** e
  não substitui a leitura dos textos de licença oficiais nem uma revisão legal.
- O projecto não redistribui estas dependências: não há código incorporado (*vendored*), bundles, artefactos
  Flatpak publicados ou binários de terceiros no repositório. A redistribuição de dependências
  está **fora do âmbito** desta auditoria e exigiria uma decisão separada.
- Não foi adicionada nenhuma dependência nova; as versões mínimas pedidas pelo build
  (`CMakeLists.txt`: Qt 6.8, ECM 6.0.0) são inferiores às instaladas e verificadas acima.
