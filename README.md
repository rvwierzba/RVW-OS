<p align="center">
  <img src="media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="420">
</p>

<p align="center">
  <b>Leve, bonito, sem bloatware e compatível com programas do Windows.</b><br>
  Sistema operacional livre em português, inglês e espanhol, baseado no <a href="https://github.com/LiberNT/LiberNT">LiberNT</a> (NT 10.0).
</p>

<p align="center">
  <a href="https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso"><img src="https://img.shields.io/badge/Baixar_a_ISO-1f55e6?style=for-the-badge" alt="Baixar a ISO do RVW OS" height="44"></a><br>
  <sub>64 bits, grátis e de código aberto</sub>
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
    <td><img src="docs/assets/terminal.png" alt="Terminal: comandos do Windows e do Linux"></td>
    <td><img src="docs/assets/light.png" alt="Tema claro"></td>
  </tr>
  <tr>
    <td align="center">Terminal: comandos do Windows e do Linux</td>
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
  <tr>
    <td><img src="docs/assets/winrvw.png" alt="WinRVW"></td>
    <td><img src="docs/assets/google.png" alt="Entrar com o Google, se quiser"></td>
  </tr>
  <tr>
    <td align="center">WinRVW</td>
    <td align="center">Entrar com o Google, se quiser</td>
  </tr>
  <tr>
    <td><img src="docs/assets/welcome.png" alt="Boas-vindas com o estado do antivírus"></td>
    <td><img src="docs/assets/drive.png" alt="Google Drive oficial, já instalado"></td>
  </tr>
  <tr>
    <td align="center">Boas-vindas com o estado do antivírus</td>
    <td align="center">Google Drive oficial, já instalado</td>
  </tr>
</table>

## O que ele tem

- **Dock** central e translúcida. Todo programa instalado aparece nela sozinho.
- **Dois temas, Dark e Light:** o escuro é o padrão, e a troca em **Configurações → Personalização** muda janelas, menus, Dock e papel de parede juntos.
- **Botões de janela redondos** à direita, ponteiro preto com brilho e anel de espera azul.
- **Três idiomas** nas telas principais e no instalador: português, inglês e espanhol.
- **Antivírus já ligado:** interface própria sobre o motor livre ClamAV. Verifica sozinho downloads, Área de Trabalho e pen drives, confere os programas da internet antes de abrir e isola ameaças. Você também escolhe o que verificar: pastas, discos ou programas.
- **Boas-vindas no primeiro uso:** uma tela mostra que o antivírus está trabalhando e leva ao tema, aos programas e à conta.
- **Os atalhos que você já conhece:** `Win+Shift+S` captura a tela, `Win+V` abre o histórico da área de transferência, `Win+Tab` mostra as janelas e `Win+L` bloqueia. A lista completa está no [manual](docs/manual/pt.md#atalhos-do-teclado).
- **Divida a tela sem esforço:** arraste uma janela para o lado e escolha a outra. `Win+Z` mostra as divisões prontas, a borda entre duas janelas move as duas e `Win+.` abre os emojis.
- **Sem bloatware:** nada de propaganda, telemetria, OneDrive ou programa que você não possa remover.
- **Conta do seu jeito:** uma conta neste computador, sem internet, ou a sua conta do Google, se quiser. O **programa oficial do Google Drive** já vem instalado e mostra os seus arquivos como um disco.
- **Um Terminal só para tudo:** `cls` e `clear`, `dir` e `ls -la` funcionam na mesma janela, com abas e opção de administrador.
- **Linux e Docker quando precisar:** `wsl --install` instala o Ubuntu e `wsl --install docker` instala o Docker.
- **Compatível** com instaladores `.exe` e `.msi` de 64 e 32 bits, pela arquitetura NT 10.0.

### Programas padrão

Já vêm na ISO e são instalados sozinhos no idioma do sistema, sem perguntas e sem internet. Só o Google Drive é baixado do Google, na primeira conexão.

| Programa | Abre |
|---|---|
| **Firefox** (único navegador) | Páginas, links e PDF |
| **OnlyOffice** | Documentos, planilhas e apresentações; salva em `.docx`, `.xlsx` e `.pptx` |
| **Media Player Classic (MPC-HC)** | Áudio e vídeo; é o player do K-Lite Codec Pack |
| **Orbit Explorer** | Pastas, discos, Este Computador, Painel de Controle e Lixeira: é o único explorador do sistema, com abas, janela dividida, pesquisa em tudo e visualização com a barra de espaço |
| **WhatsApp** | Mensagens: é o WhatsApp Web em uma janela própria, com botão na Dock |
| **Logseq Note** | Anotações, diários e páginas ligadas; é o Logseq com ícone de bloco de notas. Arquivos `.txt` abrem em uma janela simples de texto |
| **Fotos** | `.png`, `.jpg`, `.bmp`, `.gif`, `.tif` e `.ico`; programa próprio do RVW OS, com zoom, rotação, apresentação e edição no Paint |
| **WinRVW** | `.rar`, `.zip`, `.7z`, `.tar`, `.gz` e outros; programa próprio do RVW OS, com senha, divisão em partes e arquivo que se extrai sozinho |
| **Google Drive** | Os seus arquivos do Google como um disco no Orbit Explorer; programa oficial, que se atualiza sozinho |
| **Antigravity CLI** | A inteligência artificial do Google no Terminal: digite `agy` e entre com a sua conta |

A única pergunta é se você quer também o aplicativo **Google Antigravity**, a inteligência artificial do Google para criar e programar.

### Conta do Google (opcional)

No primeiro uso você escolhe entre **usar uma conta neste computador** ou **entrar com o Google**. Com o Google, o seu nome e a sua foto aparecem no sistema, e o RVW OS oferece o Google Drive, o Antigravity e o KDE Connect, que liga o computador ao seu celular Android. O login acontece na página do Google, no Firefox: o RVW OS não vê a sua senha e pede só nome, e-mail e foto. O Google Drive tem login próprio, feito também no Firefox: se a sua conta já estiver aberta, basta escolhê-la.

## Instalar

1. [Baixe a ISO](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso).
2. Grave em um pendrive com o [Rufus](https://rufus.ie), ou abra a ISO numa máquina virtual (UEFI, 4 GB de memória, 32 GB de disco).
3. Inicie por ela, abra **Install RVW OS**, escolha o idioma e siga o instalador.

<sub>\* Projeto novo, em evolução. Faça backup antes de instalar em um disco com arquivos seus.</sub>

Requisitos, máquinas virtuais e solução de problemas estão no [manual](docs/manual/pt.md).

## Atualizações e segurança

- **Vêm deste repositório.** O sistema consulta a última [versão](https://github.com/rvwierzba/RVW-OS/releases), confere o SHA-256 e instala em **Configurações → Atualização do RVW OS**.
- **Cada mudança na `master` vira versão** automaticamente. Se a compilação falhar, nada é publicado.
- **Os programas se atualizam sozinhos**, uma vez por dia, a partir do site de cada fabricante. Dá para desligar na mesma tela.
- **O antivírus** renova as vacinas a cada 6 horas e o próprio motor quando a Cisco publica uma versão nova.
- **As correções de segurança do LiberNT** e as versões novas dos programas da ISO chegam toda segunda-feira num pull request, sem tocar no que é do RVW OS.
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

O RVW OS é baseado no [LiberNT](https://github.com/LiberNT/LiberNT) e no [ReactOS](https://reactos.org) e mantém as licenças originais ([COPYING](COPYING), [CREDITS.md](CREDITS.md)). O nome e o logotipo LiberNT pertencem ao projeto LiberNT; por isso o RVW OS usa [nome e arte próprios](TRADEMARK.md). Firefox, OnlyOffice, MPC-HC, ClamAV e Antigravity pertencem aos seus autores. O WinRVW usa o motor livre do [7-Zip](https://www.7-zip.org), de Igor Pavlov. Sem vínculo com a Microsoft.
