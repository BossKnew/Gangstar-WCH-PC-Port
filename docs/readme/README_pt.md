<div align="center">

<img src="../icon.png" alt="Ícone de Gangstar: West Coast Hustle" width="120" height="120">

# Gangstar: West Coast Hustle para PC

**Jogue este clássico no Windows com mouse e teclado.**

[![Versão para PC](https://img.shields.io/badge/release-v1.3.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Plataforma – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![Licença – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | [Español](README_es.md) | [Français](README_fr.md) | [日本語](README_ja.md) | [한국어](README_ko.md) | **[Português (Brasil)](README_pt.md)** | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | [繁體中文](README_zh-Hant.md)

<img src="../gwch-01.jpg" alt="Menu principal" width="49%"> <img src="../gwch-02.jpg" alt="Carro no píer com uma roda-gigante ao fundo" width="49%">

</div>

> [!NOTE]
> **Agradecimentos especiais** a [@jessicanataliagta](https://github.com/jessicanataliagta) e a todos que contribuíram para o [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp). O trabalho deles foi uma referência valiosa para esta adaptação.

## ✨ Destaques

- Jogue em **até 4K a 60 FPS** e ajuste a distância de renderização e a densidade de veículos e pedestres.
- Em hardware compatível, escolha **FSR 3 ou XeSS** separadamente para o aumento de resolução e a geração de quadros.
- A versão portátil já inclui as bibliotecas gráficas necessárias. Você pode jogar sem instalar ferramentas de desenvolvimento.

<a name="requirements"></a>

## 💻 Requisitos do sistema

- Windows 10 ou 11 (x64) e uma GPU compatível com Direct3D 12.
- Uma cópia própria e autorizada de **Gangstar: West Coast Hustle HD 3.1.2** para Android. O ZIP não inclui o APK original nem o pacote de dados.

## 📦 Instalação

1. Baixe o ZIP para Windows x64 em [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) e extraia o conteúdo em uma pasta com permissão de gravação. Mantenha as DLLs na mesma pasta que `GangstarWCH.exe`.
2. Coloque apenas um APK original, sem modificações, em `GameFiles`. O nome do arquivo é livre.
3. Extraia o pacote de dados em `GameFiles\Data` ou em qualquer subpasta. O jogo localiza os arquivos automaticamente, então você pode manter estruturas como `GameFiles\Data\gameloft\games\gangstar`.
4. Execute `GangstarWCH.exe`. Mantenha o APK e os arquivos extraídos no lugar, pois o jogo precisa deles sempre que é iniciado.

<details>
<summary>Verificar os arquivos do jogo</summary>

Na pasta do jogo, execute `.\GangstarWCH.exe --verify-files` para verificar o APK e armazenar os arquivos de menu e idioma em cache sem iniciar o jogo.

**SHA-256 do APK compatível** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 Idiomas

A **compilação padrão a partir do código-fonte** oferece os sete idiomas originais do jogo — inglês, francês, alemão, espanhol, italiano, japonês e português do Brasil.

O **ZIP para Windows disponível em Releases** também inclui chinês simplificado, chinês tradicional, coreano, russo e turco, totalizando 12 idiomas. O jogo mantém o idioma escolhido após as atualizações.

Escolha o idioma em **Options → General** e clique em **OK**.

## 💾 Progresso e configurações

Antes de atualizar, faça uma cópia de segurança da pasta `userdata`, que fica ao lado do executável.

| Arquivo | Conteúdo |
| --- | --- |
| `Gangstar2.sav` | Progresso salvo nos pontos de controle |
| `Gangstar2.preferences` | Idioma e preferências do jogo |
| `pc-settings.ini` | Configurações de exibição e gráficos |

As capturas de tela e os registros (`run.log` e `run.csv`) ficam na pasta do jogo. O jogo pode recriar a pasta `cache`.

## 🎮 Controles

| Ação | Comando |
| --- | --- |
| Andar ou dirigir | WASD ou setas |
| Olhar ao redor / mirar | Mova o mouse / mantenha o botão direito pressionado |
| Atacar | Botão esquerdo do mouse ou barra de espaço |
| Trocar de arma | Role a roda do mouse sem usar a mira telescópica |
| Ajustar o zoom da mira telescópica | Roda do mouse |
| Entrar ou sair de um veículo | F |
| Entrar em uma loja a pé no local indicado | E |
| Usar o minimapa ou o rádio | Segure Alt e clique ou arraste |
| Mapa / pular / confirmar | Tab / Backspace / Enter |
| Tela cheia sem bordas / captura de tela em BMP | F11 / F12 |

Segure o botão direito do mouse para mirar e solte para destravar a mira. A assistência de mira dá preferência a alvos próximos e visíveis no centro da tela.

A pé, atacar com o botão esquerdo ou a barra de espaço também pode travar a mira em um inimigo próximo. A mira continua travada mesmo se você parar de atacar ou mover o mouse. Pressione e solte o botão direito para destravá-la.

Feche a janela para sair do jogo.

## 🖥️ Exibição e gráficos

| Menu | Configurações (valores padrão em negrito) |
| --- | --- |
| Exibição | 720p, 1080p, **1440p**, 2160p · 30 ou **60 FPS** · **Modo janela** · **VSync desligado** |
| Gráficos | **SMAA alto** · **AF 16×** · **Distância de renderização 6×** · **Densidade de veículos e pedestres 2×** |
| Avançado | Aumento de resolução e geração de quadros **desativados** · Perfil **Qualidade** · Multiplicador **2×** |

O limite de FPS se aplica aos quadros renderizados. Os quadros gerados não fazem o tempo avançar no jogo. O aumento de resolução bloqueia o ajuste de suavização de serrilhado e mantém o HUD na resolução de saída.

<details>
<summary>Opções válidas apenas para a execução atual</summary>

`--fps 30`, `--draw-distance 1` a `12`, `--traffic 1` a `4`, `--pedestrians 1` a `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ Compilar a partir do código-fonte

Use as ferramentas de C++20 para x64 do Visual Studio, o SDK do Windows com `fxc.exe` e `rc.exe` e o Python 3.10 ou superior (testado com a versão 3.12). Prepare `GameFiles` na raiz do repositório conforme as instruções acima e execute os comandos a seguir no PowerShell.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>SDKs gráficos e opções de compilação</summary>

Por padrão, o jogo renderiza na resolução nativa. Para ativar o aumento de resolução e a geração de quadros, coloque os SDKs oficiais e os respectivos avisos de licença nas pastas abaixo e execute `.\Build.ps1 -SdkRoot .\sdk`.

```text
sdk/
  FidelityFX-SDK-2.4.0/
  XeSS-SDK-3.0.2/
```

- `-Python` seleciona o interpretador.
- Use `-HostOnly` se apenas o programa host em C++ mudou desde a última compilação completa. Recompile tudo após alterar o tradutor de código.
- `-RebuildLanguages` lê as planilhas privadas em `localization/` (`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`) e os arquivos `SourceHanSans.ttc` e `Rubik-VariableFont_wght.ttf` em `Fonts/` na raiz dos SDKs. Use `-RebuildChinese` para gerar novamente apenas os dois pacotes de chinês.
- `-Release` exige os dois SDKs e os cinco pacotes de idiomas locais. O script valida os pacotes e cria o ZIP com os 12 idiomas em `Release`.
- Para testar o tradutor, instale `unicorn==2.1.4` no ambiente virtual e execute `.\.venv\Scripts\python.exe tools\check_lift.py`. O teste compara a execução do código ARM e Thumb com a da tradução para x64.

Se você já usa `../GangstarWCH-Android` com o APK e a pasta de dados `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB`, pode manter essa estrutura.

</details>

## 🧩 Compatibilidade

Durante a compilação, o tradutor converte as instruções ARM e Thumb da biblioteca do jogo para Android (versão 3.1.2) em instruções x64. O host do Windows usa Direct3D 12, XAudio2 e Media Foundation. Os serviços de loja, cobrança, análise e web do Android estão desativados. Os testes ainda não abrangem toda a história nem todas as configurações de GPU.

## ⚖️ Licença

**A [licença MIT](../../LICENSE) se aplica apenas ao código original da camada de compatibilidade deste projeto**, incluindo o host do Windows, o tradutor de código e os adaptadores de plataforma.

Ela não concede direitos sobre o APK, o pacote de dados, o código original ou traduzido do jogo, o ícone, a arte, as fontes ou os textos localizados do jogo. Os [componentes de terceiros](../../THIRD_PARTY_NOTICES.md) mantêm suas próprias licenças. O ZIP inclui `LICENSE` e `licenses/`.

Este projeto não oficial é independente da Gameloft.
