# RVW OS

> A lightweight, bloat-free custom OS based on **LiberNT** (NT 10.0), focused on `.exe`/`.msi` compatibility and a translucent hybrid **Windows 11 + macOS** shell.

## 🎯 Visão do Projeto
O **RVW OS** é um projeto autoral criado a partir de um fork do [LiberNT](https://github.com/LiberNT/LiberNT). O objetivo é oferecer um sistema operacional leve, rápido e sem bloatware, mantendo compatibilidade com aplicativos Windows (`.exe`, `.msi`) e drivers modernos, mas com uma identidade visual própria, limpa e translúcida.

## ✨ Principais Diretrizes
- **Base NT 10.0:** Kernel e drivers aproveitando a arquitetura moderna do LiberNT.
- **Zero Bloatware:** Sem telemetria, propagandas, Copilot/assistentes forçados ou aplicativos desnecessários.
- **Interface Híbrida (Win 11 + macOS):**
  - **Dark Mode** como tema padrão (com suporte a Light Mode).
  - Translucidez / efeito vidro (*glassmorphism* / DWM blur) acentuada.
  - **Dock inferior centralizada** substituindo a taskbar tradicional.
  - Controles de janela (`-`, `□`, `X`) mantidos no canto superior direito (padrão Windows), mas menores e arredondados/circulares (estilo macOS).
- **Aplicativos Padrão:**
  - Navegador: **Firefox**
  - Suíte de Escritório: **OnlyOffice**
  - Mídia: **K-Lite Codec Pack / MPC-HC**

## 📂 Documentação do Projeto
- [`RVW_OS_SPEC.md`](./RVW_OS_SPEC.md) — Especificação detalhada de UI/UX, branding e diretrizes para agentes de código (Antigravity / Claude Code).
- `AGENTS.md` *(original do LiberNT)* — Convenções técnicas de build, arquitetura e testes da base NT.

## 🛠️ Como Compilar (Resumo)
O build é feito via **WSL2 (Linux)** usando o toolchain do RosBE / Clang / Ninja, seguindo o guia oficial da base LiberNT:

```bash
# Clonar seu fork
git clone [https://github.com/rvwierzba/RVW-OS.git](https://github.com/rvwierzba/RVW-OS.git)
cd RVW-OS

# Adicionar upstream para atualizações futuras
git remote add upstream [https://github.com/LiberNT/LiberNT.git](https://github.com/LiberNT/LiberNT.git)
