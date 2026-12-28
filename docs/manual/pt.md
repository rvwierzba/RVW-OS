<p align="center"><img src="../../media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="260"></p>

# Manual do RVW OS

**Português** · [English](en.md) · [Español](es.md) · [Página do projeto](https://rvwierzba.github.io/RVW-OS/)

- [Instalar](#instalar)
- [Usar](#usar)
- [Programas](#programas)
- [Antivírus](#antivírus)
- [Atualizar](#atualizar)
- [Resolver problemas](#resolver-problemas)
- [Compilar](#compilar)
- [Onde fica cada parte](#onde-fica-cada-parte)
- [Publicar uma versão](#publicar-uma-versão)
- [Trazer correções do LiberNT](#trazer-correções-do-libernt)

## Instalar

### O que você precisa

| | Mínimo | Recomendado |
|---|---|---|
| Processador | 64 bits (amd64) | 4 núcleos |
| Memória | 3 GB | 4 GB ou mais |
| Disco | 20 GB | 32 GB ou mais |
| Firmware | UEFI ou BIOS | UEFI, com Secure Boot desligado |
| Internet | Não | Sim, para baixar os programas padrão |

> [!WARNING]
> O sistema é experimental. Faça backup e comece por uma máquina virtual. Nunca instale em um disco com dados que você não pode perder.

### Passo a passo

1. Baixe a [RVW-OS.iso](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso). Para conferir o arquivo, compare o resultado de `certutil -hashfile RVW-OS.iso SHA256` com `RVW-OS.iso.sha256`, publicado na mesma versão.
2. Grave em um pendrive com o [Rufus](https://rufus.ie), ou abra a ISO como DVD na máquina virtual.
3. Inicie por ela. O sistema abre direto da ISO, sem mexer no seu disco, para você experimentar.
4. Abra **Install RVW OS** na área de trabalho e escolha o idioma e o teclado. O instalador muda de idioma na hora.
5. Escolha o disco ou a partição. Nada é apagado antes de você clicar em **Instalar**.
6. Dê um nome ao computador e crie a conta. Senha em branco faz o sistema entrar sozinho.
7. Marque que fez backup, clique em **Instalar** e, no fim, em **Reiniciar**. Retire o pendrive.

![Instalador em português](../assets/setup.png)

Na primeira vez que o sistema inicia, um assistente oferece os [programas padrão](#programas). Para abri-lo depois, procure por **Componentes opcionais** no menu Iniciar.

### Máquina virtual

- **VirtualBox:** tipo *Windows 11 (64-bit)*, EFI ligado, 4 GB de memória, 32 GB de disco SATA.
- **VMware:** *Windows 10 x64*, firmware UEFI, Secure Boot desligado.
- **Hyper-V:** Geração 2, Secure Boot desligado.
- **QEMU:** `qemu-system-x86_64 -machine q35 -accel kvm -cpu host -smp 4 -m 4096 -bios OVMF.fd -cdrom RVW-OS.iso -hda disco.qcow2`. Sem aceleração (`-accel tcg`), use `-cpu max,-avx2,-avx,-fma,-f16c`: a emulação de AVX do QEMU 8.2 derruba o compositor de janelas.

## Usar

- **Dock:** clique no ícone para abrir; o ponto embaixo indica que o programa está aberto. Todo programa instalado é fixado uma vez. Clique com o botão direito para desafixar.
- **Tema claro ou escuro:** **Configurações → Personalização → Modo do tema**. A troca atinge janelas, menus e barras de título.
- **Papel de parede:** **Configurações → Personalização → Tela de fundo**. Há seis imagens incluídas.
- **Ponteiro:** **Configurações → Acessibilidade → Estilo do ponteiro do mouse**. O padrão é o preto; há também branco e invertido.
- **Idioma:** **Configurações → Hora e idioma → Idioma e região**. Saia da conta e entre de novo para concluir.
- **Atalhos:** `Win` abre o menu Iniciar, `Win+R` executa, `Win+E` abre o Explorador, `Win+I` abre as Configurações.

![Configurações](../assets/settings.png)

## Programas

| Programa | Padrão para | Origem |
|---|---|---|
| Firefox | http, https, HTML e PDF | mozilla.org |
| OnlyOffice | Documentos; salva em `.docx`, `.xlsx`, `.pptx` | github.com/ONLYOFFICE |
| Media Player Classic (MPC-HC) | Áudio e vídeo | github.com/clsid2/mpc-hc |
| 7-Zip | `.rar`, `.7z`, `.tar`, `.gz` | github.com/ip7z |
| Google Antigravity | Inteligência artificial; entre com a conta Google | antigravity.google |

O assistente também oferece bibliotecas que muitos programas pedem: Visual C++, .NET pelo Wine Mono, codecs do FFmpeg e PowerShell 7. Cada pacote é conferido pela assinatura digital ou pelo SHA-256 antes de instalar.

**Terminal.** O Windows Terminal da Microsoft não abre no RVW OS, porque depende do Windows.UI.Xaml, que só existe no Windows. O Terminal do sistema tem as mesmas cores, fonte e abas.

**WinRAR.** O 7-Zip vem no lugar por ser livre; ele abre `.rar`. Se preferir o WinRAR, baixe em rarlab.com e instale normalmente.

## Antivírus

O antivírus já vem instalado e ligado; não há nada para configurar. Na primeira conexão com a internet ele baixa as vacinas sozinho, o que leva alguns minutos. Depois disso:

- atualiza as vacinas a cada 6 horas;
- verifica os arquivos novos em **Downloads** e na **Área de Trabalho**;
- verifica a sua pasta de usuário uma vez por semana, em segundo plano;
- isola as ameaças na quarentena e avisa na tela.

Para verificar algo na hora, clique com o botão direito no arquivo, pasta ou disco e escolha **Verificar se há vírus**. As opções ficam em **Antivírus**, no menu Iniciar.

![Antivírus](../assets/antivirus.png)

**Se um arquivo bom for isolado:** abra a quarentena, tire o final `.0.quarantine` do nome e mova o arquivo de volta. `log.txt` diz de onde ele veio.

**O que ele não faz:** o motor é o [ClamAV](https://www.clamav.net), livre e mantido pela Cisco. Ele reconhece ameaças conhecidas, mas não bloqueia um programa no instante em que é aberto nem filtra sites, como alguns antivírus pagos. Continue desconfiando de anexos e links.

## Atualizar

**Configurações → Atualização do RVW OS → Verificar.** O sistema lê `lntupdate.json` na versão mais recente das [Releases](https://github.com/rvwierzba/RVW-OS/releases), baixa o pacote, confere o SHA-256 e instala mantendo seus arquivos e programas.

As atualizações da Microsoft não servem aqui: elas substituem arquivos do Windows, e o código do RVW OS é outro. As correções de segurança vêm do LiberNT, a base do sistema.

## Resolver problemas

| Problema | O que fazer |
|---|---|
| Não inicia pelo pendrive | Desligue o Secure Boot no firmware e grave de novo no modo *GPT/UEFI* |
| Tela lenta | Sem driver da placa de vídeo, o processador desenha tudo. Instale o driver em **Gerenciador de Dispositivos** |
| Um programa não abre | [Abra uma issue](https://github.com/rvwierzba/RVW-OS/issues/new) com nome, versão e a mensagem de erro |
| O sistema travou ou reiniciou | Anexe `C:\lastboot.log` e `C:\prevboot.log` à issue |

## Compilar

Em Linux ou WSL2 (Ubuntu 24.04), com 40 GB livres:

```bash
git clone https://github.com/rvwierzba/RVW-OS.git
cd RVW-OS

curl -fsSL https://raw.githubusercontent.com/LiberNT/libernt-build-toolchain/main/rosbe-unix-bootstrap.sh | sh
sudo apt-get install cmake ninja-build flex bison python3-mako python3-yaml python3-packaging glslang-tools msitools qemu-system-x86 ovmf
. ~/.local/opt/rosbe/rosbe-env.sh

scripts/feeds update mesa
./configure.sh --clang --release -a amd64 --no-feeds-update -DREACTOS_TARGET_NT=0xA00 -DBOOTLOADER_WIM_RAMDISK=ON
ninja -C output-Clang-amd64-release liberntiso
```

O resultado é `output-Clang-amd64-release/LiberNT.iso`. Os nomes internos dos alvos, das DLLs e das pastas continuam os do LiberNT: mudá-los quebraria a compatibilidade e a sincronização de correções.

Para desenvolver, use Debug e compile só o módulo alterado:

```bash
./configure.sh --clang -a amd64 --no-feeds-update
ninja -C output-Clang-amd64-debug explorer     # um módulo
ninja -C output-Clang-amd64-debug liberntimg   # disco já instalado, para testar
```

## Onde fica cada parte

| Quero mudar | Arquivos | Como aplicar |
|---|---|---|
| Logo, telas de boot, papéis de parede | `media/graphics/branding/rvw` | Troque os SVG e rode `render.py` |
| Dock, bandeja, menu Iniciar | `base/shell/explorer` | alvo `explorer` |
| Fixação automática na Dock | `base/shell/explorer/autopin.cpp` | alvo `explorer` |
| Tema: cores, botões, bordas | `media/themes/KDE/sources/rvw/rvwtheme.py` | Rode o script |
| Ponteiros | `media/cursors/rvwcursors.py` | Rode o script |
| Configurações | `base/applications/systemsettings` | alvo `systemsettings` |
| Instalador e assistente | `base/setup/libernt` | alvos `libernt` e `oobe` |
| Lista de programas padrão | `base/setup/libernt/oobeapps.inf` | arquivo de texto |
| Terminal | `base/applications/terminal` | alvo `terminal` |
| Antivírus | `base/applications/rvwguard`; versão do motor em `submodules/clamav-payload.cmake` | alvo `rvwguard` |
| Servidor de atualização | `base/setup/libernt/lntupdate.inf` | arquivo de texto |
| Traduções | `lang/<idioma>.rc` de cada módulo | `python3 scripts/rvw/i18n_check.py` |
| Esta página do projeto | `docs/template.html` e `docs/texts` | `python3 docs/build.py` |

### Idiomas

Inglês (`en-US`) é a referência; português (`pt-BR`) e espanhol (`es-ES`) acompanham sempre. Uma string que falta aparece vazia na tela, então todo texto novo entra nos três arquivos. `i18n_check.py` acusa o que falta e `%s` ou `%d` trocados; `--all` inclui os módulos secundários, ainda parciais.

## Publicar uma versão

1. Faça push ou merge na `master`.
2. O workflow **Release** compila a ISO, soma 1 ao número (1.0.0 → 1.0.1) e publica a versão. Mudanças só em documentação não geram versão.
3. O botão de download e os computadores instalados passam a usar a versão nova.

Para escolher o número: **Actions → Release → Run workflow**. Se a compilação falhar, nada é publicado.

## Trazer correções do LiberNT

Toda segunda-feira o workflow **Upstream fixes** procura commits de segurança no LiberNT e abre um pull request com os que se aplicam sem conflito. Os conflitantes ficam listados no texto. Para aceitar, basta o merge: a versão nova sai sozinha.

`python3 scripts/rvw/rebrand.py` reaplica o nome RVW OS nos textos que vierem com o nome antigo.
