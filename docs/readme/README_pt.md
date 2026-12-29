<div align="center">

<img src="../icon.png" alt="Ícone de Gangstar: West Coast Hustle" width="120" height="120">

# Gangstar: West Coast Hustle para PC

**Jogue este clássico no Windows com mouse e teclado.**

[![Versão para PC](https://img.shields.io/badge/release-v2.0.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Plataforma – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![Licença – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | [Español](README_es.md) | [Français](README_fr.md) | [日本語](README_ja.md) | [한국어](README_ko.md) | **[Português](README_pt.md)** | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | [繁體中文](README_zh-Hant.md)

<img src="../gwch-04.webp" alt="Menu principal" width="49%"> <img src="../gwch-03.webp" alt="Personagem ao lado de um carro na praia, com o píer e a roda-gigante ao fundo" width="49%">

</div>

> [!NOTE]
> **Agradecimentos especiais** a [@jessicanataliagta](https://github.com/jessicanataliagta) e a todos que contribuíram para o [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp). O trabalho deles foi uma referência valiosa para esta adaptação.

## ✨ Destaques

- Jogue em resoluções de **até 4K a 60 FPS**. Ajuste a distância de renderização, a densidade do trânsito e a quantidade de pedestres.
- Em **Opções → Avançado**, você pode ativar separadamente as sombras aprimoradas, a iluminação global e os reflexos aprimorados.
- Em hardware compatível, escolha **XeSS** para o upscaling.
- A versão portátil já inclui as bibliotecas gráficas necessárias. Você pode jogar sem instalar ferramentas de desenvolvimento.

<a name="requirements"></a>

## 💻 Requisitos do sistema

- Windows 10 ou 11 (x64) e uma GPU compatível com Direct3D 12.
- Uma cópia licenciada de **Gangstar: West Coast Hustle HD 3.1.2** para Android. O ZIP não inclui o APK original nem o pacote de dados.

## 📦 Instalação

1. Baixe o ZIP para Windows x64 na seção [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) e extraia o conteúdo em uma pasta com permissão de gravação. Mantenha `libxess.dll` na mesma pasta que `GangstarWCH.exe`.
2. Coloque apenas um APK original, sem modificações, em `GameFiles`. O nome do arquivo é livre.
3. Extraia o pacote de dados em `GameFiles\Data` ou em qualquer subpasta. O jogo localiza os arquivos automaticamente, por isso você pode manter a estrutura original das pastas, como em `GameFiles\Data\gameloft\games\gangstar`.
4. Execute `GangstarWCH.exe`. Deixe o APK e os arquivos extraídos nas respectivas pastas. O jogo precisa deles sempre que você o inicia.

<details>
<summary>Verificar os arquivos do jogo</summary>

Na pasta do jogo, execute `.\GangstarWCH.exe --verify-files` para verificar o APK e armazenar os arquivos de menu e idioma em cache sem iniciar o jogo.

**SHA-256 do APK compatível** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 Idiomas

Se você **compilar o jogo a partir do código-fonte** com as configurações padrão, terá acesso aos sete idiomas originais do jogo — inglês, francês, alemão, espanhol, italiano, japonês e português do Brasil.

O **ZIP para Windows disponível em Releases** também inclui chinês simplificado, chinês tradicional, coreano, russo e turco, totalizando 12 idiomas. O jogo mantém o idioma escolhido após as atualizações.

Escolha o idioma em **Options → General** e clique em **OK**.

## 💾 Progresso e configurações

Antes de atualizar o jogo, faça um backup da pasta `userdata`. Ela fica no mesmo diretório que o executável.

| Arquivo | Conteúdo |
| --- | --- |
| `Gangstar2.sav` | Progresso salvo nos pontos de controle |
| `Gangstar2.preferences` | Idioma e preferências do jogo |
| `pc-settings.ini` | Configurações de exibição e gráficos |

O jogo salva as capturas de tela e os arquivos de log (`run.log` e `run.csv`) na pasta do jogo e pode recriar a pasta `cache` se necessário.

## 🎮 Controles

| Ação | Comando |
| --- | --- |
| Andar ou dirigir | WASD ou setas |
| Olhar ao redor / mirar | Mova o mouse / mantenha o botão direito pressionado |
| Atacar | Botão esquerdo do mouse ou barra de espaço |
| Trocar de arma | Gire a roda do mouse quando não estiver usando a mira telescópica |
| Ajustar o zoom da mira telescópica | Roda do mouse |
| Entrar ou sair de um veículo | F |
| Entrar em uma loja | Vá a pé até o marcador amarelo e pressione E |
| Usar o minimapa ou o rádio | Mantenha Alt pressionado e clique ou arraste o cursor |
| Mapa / pular / confirmar | Tab / Backspace / Enter |
| Alternar o modo de tela cheia sem bordas / salvar uma captura de tela em BMP | F11 / F12 |

Mantenha o botão direito do mouse pressionado para mirar. Solte o botão para destravar a mira. A assistência de mira dá preferência a alvos próximos e visíveis no centro da tela.

Quando você está a pé e ataca com o botão esquerdo do mouse ou a barra de espaço, a mira pode travar automaticamente em um inimigo próximo. A mira continua travada mesmo se você parar de atacar ou mover o mouse. Pressione e solte o botão direito para destravá-la.

Feche a janela para sair do jogo.

## 🖥️ Exibição e gráficos

| Menu | Configurações (valores padrão em negrito) |
| --- | --- |
| Tela | 720p, 1080p, **1440p**, 2160p · 30 ou **60 FPS** · **Modo de janela** · **VSync desligado** |
| Gráficos | **SMAA alto** · **Filtragem anisotrópica 16×** · **Distância de renderização 6×** · **Densidade de veículos e pedestres 2×** |
| Avançado | XeSS **Desativado** / Qualidade (1,5×) / Equilibrado (1,7×) / Desempenho (2×) · Os três efeitos **desativados** |

Com o upscaling ativado, o ajuste de suavização de serrilhado fica bloqueado e a interface continua na resolução de saída.

Os três efeitos funcionam tanto na resolução nativa quanto com XeSS.

- **Iluminação global (SSGI)** — Simula a luz que se reflete entre superfícies próximas. Uma parede iluminada pode dar um toque de cor à calçada ao lado. Esse tom se dissipa quando a parede sai de cena. Com as sombras aprimoradas, as superfícies na sombra refletem menos luz e a luz azulada do céu fica mais perceptível nessas áreas.
- **Sombras aprimoradas** combina as sombras dinâmicas de prédios, árvores, personagens e veículos com as sombras de contato (GTAO) sob os pés, sob os pneus e nos cantos. Se a oclusão ambiental já estava ativada, os dois efeitos passam a funcionar juntos e podem aumentar a carga da GPU.
- **Reflexos aprimorados** — Os reflexos do ambiente na pintura e nos vidros dos carros mudam com o ângulo da câmera. Na água próxima, as ondulações distorcem os reflexos dos objetos visíveis na tela.

<details>
<summary>Opções de inicialização válidas apenas para a sessão atual</summary>

`--fps 30`, `--draw-distance 1` a `12`, `--traffic 1` a `4`, `--pedestrians 1` a `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ Compilar a partir do código-fonte

Use as ferramentas de compilação do Visual Studio para x64 com suporte a C++20, o SDK do Windows com `fxc.exe` e `rc.exe` e o Python 3.10 ou superior (testado com a versão 3.12). Prepare `GameFiles` na raiz do repositório conforme as instruções acima e execute os comandos a seguir no PowerShell.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>SDK do XeSS e opções de compilação</summary>

Por padrão, o jogo usa a resolução nativa. Para ativar o upscaling, coloque o SDK oficial do Intel XeSS e seus avisos de licença na pasta abaixo e execute `.\Build.ps1 -SdkRoot .\sdk`.

```text
sdk/
  XeSS-SDK-3.0.2/
```

- `-Python` seleciona o interpretador.
- Use `-HostOnly` se você alterou apenas o aplicativo host em C++ desde a última compilação completa. Recompile tudo após alterar o tradutor de código.
- `-RebuildLanguages` lê as planilhas de tradução privadas em `localization/` (`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`) e os arquivos `SourceHanSans.ttc` e `Rubik-VariableFont_wght.ttf` em `Fonts/` na raiz dos SDKs. Use `-RebuildChinese` para gerar novamente apenas os pacotes de chinês simplificado e tradicional.
- `-Release` exige o SDK do XeSS e os cinco pacotes de idiomas locais. O script valida os pacotes e cria o ZIP com os 12 idiomas em `Release`.
- Para testar o tradutor, instale `unicorn==2.1.4` no ambiente virtual e execute `.\.venv\Scripts\python.exe tools\check_lift.py`. O teste compara os resultados da execução do código ARM e Thumb original com os da versão traduzida para x64.

Se você já usa `../GangstarWCH-Android` com o APK e a pasta de dados `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB`, pode manter essa estrutura.

</details>

## 🧩 Compatibilidade

Durante a compilação, o tradutor converte as instruções ARM e Thumb da biblioteca do jogo para Android (versão 3.1.2) em instruções x64. O aplicativo host para Windows usa Direct3D 12, XAudio2 e Media Foundation. A loja, o sistema de pagamentos, a coleta de estatísticas e os serviços web da versão para Android estão desativados. Os testes ainda não abrangem toda a história nem todas as configurações de GPU.

## ⚖️ Licença

**A [licença MIT](../../LICENSE) se aplica apenas ao código original da camada de compatibilidade deste projeto**, incluindo o aplicativo host para Windows, o tradutor de código e os adaptadores de plataforma.

Ela não concede direitos sobre o APK, o pacote de dados, o código original ou traduzido do jogo, o ícone, a arte, as fontes ou os textos localizados do jogo. Os [componentes de terceiros](../../THIRD_PARTY_NOTICES.md) mantêm suas próprias licenças. O ZIP inclui `LICENSE` e `licenses/`.

Este projeto não oficial é independente da Gameloft.
