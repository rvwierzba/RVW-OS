<p align="center">
  <img src="media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="420">
</p>

<p align="center">
  <b>Leve, bonito, sem bloatware e compatível com programas do Windows.</b><br>
  Sistema operacional livre em português, inglês e espanhol, baseado no <a href="https://github.com/LiberNT/LiberNT">LiberNT</a> (NT 10.0).
</p>

<p align="center">
  <a href="https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso"><img src="https://img.shields.io/badge/Baixar_a_ISO-64_bits-1fbf8f?style=for-the-badge&labelColor=1f55e6" alt="Baixar a ISO do RVW OS" height="44"></a>
</p>

<p align="center">
  <a href="https://rvwierzba.github.io/RVW-OS/">Página do projeto</a> ·
  <a href="docs/manual/pt.md">Manual</a> ·
  <a href="https://github.com/rvwierzba/RVW-OS/releases">Todas as versões</a> ·
  <a href="https://github.com/rvwierzba/RVW-OS/issues/new">Relatar um problema</a>
</p>

<div align="center">

**Português** · [English](README.en.md) · [Español](README.es.md)

</div>

![Área de trabalho do RVW OS](docs/assets/desktop.png)

<table>
  <tr>
    <td><img src="docs/assets/start.png" alt="Menu Iniciar"></td>
    <td><img src="docs/assets/settings.png" alt="Configurações"></td>
  </tr>
  <tr>
    <td align="center">Menu Iniciar</td>
    <td align="center">Configurações</td>
  </tr>
  <tr>
    <td><img src="docs/assets/terminal.png" alt="Terminal com abas"></td>
    <td><img src="docs/assets/light.png" alt="Tema claro"></td>
  </tr>
  <tr>
    <td align="center">Terminal com abas</td>
    <td align="center">Tema claro</td>
  </tr>
  <tr>
    <td><img src="docs/assets/antivirus.png" alt="Antivírus"></td>
    <td><img src="docs/assets/setup-desktop.png" alt="Instalador"></td>
  </tr>
  <tr>
    <td align="center">Antivírus</td>
    <td align="center">Instalador</td>
  </tr>
</table>

## O que ele tem

- **Dock** central e translúcida. Todo programa instalado aparece nela sozinho.
- **Tema escuro por padrão**, com tema claro em **Configurações → Personalização**.
- **Botões de janela redondos** à direita, ponteiro preto com brilho e anel de espera azul.
- **Três idiomas** nas telas principais e no instalador: português, inglês e espanhol.
- **Antivírus já ligado:** o motor livre ClamAV com interface própria. Verifica sozinho o que chega em Downloads e na Área de Trabalho e isola ameaças.
- **Sem bloatware:** nada de propaganda, telemetria, OneDrive ou programa que você não possa desmarcar.
- **Compatível** com instaladores `.exe` e `.msi` de 64 e 32 bits, pela arquitetura NT 10.0.

### Programas padrão

O assistente do primeiro boot baixa cada um do site oficial, confere a assinatura ou o SHA-256 e o deixa como padrão. Precisa de internet.

| Programa | Abre |
|---|---|
| **Firefox** (único navegador) | Páginas, links e PDF |
| **OnlyOffice** | Documentos, planilhas e apresentações; salva em `.docx`, `.xlsx` e `.pptx` |
| **Media Player Classic (MPC-HC)** | Áudio e vídeo; é o player do K-Lite Codec Pack |
| **7-Zip** | `.rar`, `.7z`, `.tar`, `.gz` e outros |
| **Google Antigravity** | Inteligência artificial para criar e programar; entre com a sua conta Google |

## Instalar

1. [Baixe a ISO](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso).
2. Grave em um pendrive com o [Rufus](https://rufus.ie), ou abra a ISO numa máquina virtual (UEFI, 4 GB de memória, 32 GB de disco).
3. Inicie por ela, abra **Install RVW OS**, escolha o idioma e siga o instalador.

> [!WARNING]
> O RVW OS é experimental. Teste primeiro numa máquina virtual e não instale em um computador com dados sem backup.

Requisitos, máquinas virtuais e solução de problemas estão no [manual](docs/manual/pt.md).

## Atualizações e segurança

- **Vêm deste repositório.** O sistema consulta a última [versão](https://github.com/rvwierzba/RVW-OS/releases), confere o SHA-256 e instala em **Configurações → Atualização do RVW OS**.
- **Cada mudança na `master` vira versão** automaticamente. Se a compilação falhar, nada é publicado.
- **As correções de segurança do LiberNT** chegam toda segunda-feira num pull request, sem tocar no que é do RVW OS.
- **As atualizações da Microsoft não se aplicam:** elas trocam arquivos do Windows, e o código aqui é outro.

## Desenvolver

```bash
. ~/.local/opt/rosbe/rosbe-env.sh
scripts/feeds update mesa
./configure.sh --clang --release -a amd64 --no-feeds-update -DREACTOS_TARGET_NT=0xA00 -DBOOTLOADER_WIM_RAMDISK=ON
ninja -C output-Clang-amd64-release liberntiso
```

| Documento | Para quê |
|---|---|
| [Manual](docs/manual/pt.md) | Instalar, usar, compilar e publicar |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Enviar mudanças |
| [AGENTS.md](AGENTS.md) | Regras de engenharia, para pessoas e agentes de código |
| [CODING_STYLE.md](CODING_STYLE.md) | Estilo de código |
| [Identidade visual](media/graphics/branding/rvw/README.md) | Logo, cores e papéis de parede |

## Créditos e licença

O RVW OS é baseado no [LiberNT](https://github.com/LiberNT/LiberNT) e no [ReactOS](https://reactos.org) e mantém as licenças originais ([COPYING](COPYING), [CREDITS.md](CREDITS.md)). O nome e o logotipo LiberNT pertencem ao projeto LiberNT; por isso o RVW OS usa [nome e arte próprios](TRADEMARK.md). Firefox, OnlyOffice, MPC-HC, 7-Zip, ClamAV e Antigravity pertencem aos seus autores. Sem vínculo com a Microsoft.
