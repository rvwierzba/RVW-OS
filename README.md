# RVW OS

Sistema operacional leve e sem bloatware baseado no **LiberNT** (NT 10.0), focado em compatibilidade com pacotes `.exe` e `.msi`, reconhecimento de hardware e uma interface translúcida híbrida inspirada no Windows 11 e no macOS.

## Visão Geral e Princípios

O **RVW OS** é um fork independente do [LiberNT](https://github.com/LiberNT/LiberNT) voltado para uso próprio e estudo de sistemas operacionais.

- **Base e Compatibilidade:** Manter intacta a arquitetura NT 10.0, o suporte a drivers e os identificadores internos de API/versão usados por instaladores `.exe` e `.msi` para não quebrar compatibilidade.
- **Zero Bloatware:** Remoção de telemetria, propagandas, assistentes de IA forçados (Copilot), OneDrive e aplicativos promocionais nativos.
- **Desempenho:** Redução de processos em segundo plano na inicialização e menor consumo de memória em repouso.
- **Branding:** Alterar o nome de exibição para **RVW OS** apenas onde for seguro (tela de boot, tela "Sobre o sistema", instalador e papel de parede minimalista em dark mode).

## Interface Gráfica (Shell e UI/UX)

- **Tema Padrão:** Dark Mode (mantendo estrutura para alternância com Light Mode).
- **Acabamento Visual:** Uso acentuado de translucidez e desfoque (glassmorphism / DWM blur) na Dock, janelas, menus e launcher.
- **Dock Inferior:** Substituição da taskbar tradicional por uma dock centralizada na parte inferior, com cantos arredondados, fundo translúcido e feedback visual limpo para aplicativos abertos e fixados.
- **Controles de Janela:** Manter os botões de minimizar (`-`), maximizar/restaurar (`□`) e fechar (`X`) na posição padrão do Windows (canto superior direito), mas redesenhados em formato menor e circular/arredondado ao estilo macOS.

## Aplicativos Padrão

Substituições definidas em vez dos softwares padrão da Microsoft:

- **Navegador:** Firefox
- **Suíte de Escritório:** OnlyOffice
- **Player de Mídia:** K-Lite Codec Pack / Media Player Classic (MPC-HC)

## Diretrizes para Agentes de Código (Antigravity / Claude Code)

- Antes de alterar qualquer arquivo de interface, ler o `AGENTS.md` original do repositório (se presente) e mapear exatamente os diretórios do shell, taskbar, DWM e decoração de janelas.
- Trabalhar sempre em branches isoladas e em incrementos pequenos (MVP), validando um módulo por vez (ex.: primeiro os botões de janela, depois a Dock).
- Identificar o comando de compilação parcial para recompilar apenas o módulo de UI alterado, evitando full rebuilds desnecessários.
- Não modificar `ntoskrnl` ou drivers sem autorização explícita e plano de rollback.

## Configuração Inicial e Build

O projeto é compilado em ambiente **WSL2 (Linux)** utilizando o toolchain do RosBE / Clang / Ninja, seguindo o fluxo base do LiberNT:

```bash
git clone [https://github.com/rvwierzba/RVW-OS.git](https://github.com/rvwierzba/RVW-OS.git)
cd RVW-OS
git remote add upstream [https://github.com/LiberNT/LiberNT.git](https://github.com/LiberNT/LiberNT.git)
```

## Créditos e Licença

Projeto baseado no LiberNT e no ReactOS. Mantém as licenças originais do repositório upstream.
