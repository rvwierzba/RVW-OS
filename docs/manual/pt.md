<p align="center"><img src="../../media/graphics/branding/rvw/rvw-logo.svg" alt="RVW OS" width="260"></p>

# Manual do RVW OS

**Português** · [English](en.md) · [Español](es.md) · [Página do projeto](https://rvwierzba.github.io/RVW-OS/)

- [Instalar](#instalar)
- [Usar](#usar)
- [Atalhos do teclado](#atalhos-do-teclado)
- [Programas](#programas)
- [Terminal](#terminal)
- [Linux e Docker](#linux-e-docker)
- [Conta do Google](#conta-do-google)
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
| Internet | Não | Sim, para atualizações |

<sub>\* Projeto novo, em evolução. Faça backup antes de instalar em um disco com arquivos seus.</sub>

### Passo a passo

1. Baixe a [RVW-OS.iso](https://github.com/rvwierzba/RVW-OS/releases/latest/download/RVW-OS.iso). Para conferir o arquivo, compare o resultado de `certutil -hashfile RVW-OS.iso SHA256` com `RVW-OS.iso.sha256`, publicado na mesma versão.
2. Grave em um pendrive com o [Rufus](https://rufus.ie), ou abra a ISO como DVD na máquina virtual.
3. Inicie por ela. O sistema abre direto da ISO, sem mexer no seu disco, para você experimentar.
4. Abra **Install RVW OS** na área de trabalho e escolha o idioma e o teclado. O instalador muda de idioma na hora.
5. Escolha o disco ou a partição. Nada é apagado antes de você clicar em **Instalar**.
6. Dê um nome ao computador e crie a conta. Senha em branco faz o sistema entrar sozinho.
7. Marque que fez backup, clique em **Instalar** e, no fim, em **Reiniciar**. Retire o pendrive.

![Instalador em português](../assets/setup.png)

Na primeira vez que o sistema inicia, os [programas](#programas) são instalados sozinhos. O assistente pergunta só duas coisas: se você quer entrar com o Google e se quer o aplicativo Google Antigravity. Para abri-lo depois, procure por **Componentes opcionais** no menu Iniciar.

Depois aparece, uma única vez, a tela de **boas-vindas**. Ela mostra se o antivírus já está protegendo o computador e leva ao tema, aos programas e à conta. Para vê-la de novo, use `Win+R` e digite `rvwwelcome`.

![Boas-vindas](../assets/welcome.png)

### Máquina virtual

- **VirtualBox:** tipo *Windows 11 (64-bit)*, EFI ligado, 4 GB de memória, 32 GB de disco SATA.
- **VMware:** *Windows 10 x64*, firmware UEFI, Secure Boot desligado.
- **Hyper-V:** Geração 2, Secure Boot desligado.
- **QEMU:** `qemu-system-x86_64 -machine q35 -accel kvm -cpu host -smp 4 -m 4096 -bios OVMF.fd -cdrom RVW-OS.iso -hda disco.qcow2`. Sem aceleração (`-accel tcg`), use `-cpu max,-avx2,-avx,-fma,-f16c`: a emulação de AVX do QEMU 8.2 derruba o compositor de janelas.

## Usar

- **Dock:** clique no ícone para abrir; o ponto embaixo indica que o programa está aberto. Todo programa instalado é fixado uma vez. Clique com o botão direito para desafixar.
- **Tema:** **Configurações → Personalização → Tema**. São dois, **Dark** e **Light**. A troca atinge janelas, menus, barras de título, Dock e o papel de parede do RVW OS; se você usa uma imagem sua, ela fica.
- **Papel de parede:** **Configurações → Personalização → Tela de fundo**. Há seis imagens incluídas.
- **Ponteiro:** **Configurações → Acessibilidade → Estilo do ponteiro do mouse**. O padrão é o preto; há também branco e invertido.
- **Idioma:** **Configurações → Hora e idioma → Idioma e região**. Saia da conta e entre de novo para concluir.
- **Atalhos:** estão todos em [Atalhos do teclado](#atalhos-do-teclado).
- **Botão direito em um programa:** **Executar** e **Executar como administrador**. Vale na Área de Trabalho, no menu Iniciar, no Orbit Explorer e na Dock.
- **Desligar:** menu Iniciar, botão no canto de baixo: Desligar, Reiniciar, Sair e Bloquear.
- **Área de Trabalho:** começa só com a Lixeira, Este Computador e o Painel de Controle. Os programas ficam na Dock e no menu Iniciar.

![Configurações](../assets/settings.png)

## Atalhos do teclado

Funcionam como no Windows.

| Teclas | O que fazem |
| --- | --- |
| `Win` ou `Ctrl+Esc` | Menu Iniciar |
| `Win+S`, `Win+Q` | Pesquisar programas e arquivos |
| `Win+Shift+S`, `Print Screen` | Capturar uma parte da tela: arraste para escolher a área, clique em uma janela ou aperte `Enter` para a tela inteira |
| `Win+Print Screen` | Capturar a tela inteira de uma vez |
| `Win+V` | Histórico da área de transferência |
| `Win+Tab` | Ver todas as janelas abertas |
| `Alt+Tab` | Trocar de janela |
| `Alt+F4` | Fechar a janela; na Área de Trabalho, desligar |
| `Alt+Espaço` | Menu da janela |
| `Win+L` | Bloquear o computador |
| `Ctrl+Alt+Del` | Bloquear, sair, alterar a senha ou abrir o Gerenciador de Tarefas |
| `Ctrl+Shift+Esc` | Gerenciador de Tarefas |
| `Win+D`, `Win+M` | Mostrar a Área de Trabalho, minimizar tudo |
| `Win+Home` | Minimizar todas, menos a janela atual |
| `Win+setas` | Encaixar a janela em uma metade ou em um quarto, maximizar e minimizar |
| `Win+Z` | Escolher a divisão da tela: metades, terços, quartos |
| `Win+Ctrl+T` | Manter a janela sempre na frente; de novo para soltar |
| `Win+.` | Emojis, direto no texto que você está escrevendo |
| `Win+Shift+C` | Pegar a cor de qualquer ponto da tela; o código é copiado |
| `Win+1` a `Win+9` | Abrir o programa daquela posição na Dock |
| `Win+E`, `Win+R`, `Win+I` | Orbit Explorer, Executar, Configurações |
| `Win+A`, `Win+N` | Ajustes rápidos, notificações e calendário |
| `Win+X` | Ferramentas do sistema |
| `Win+P`, `Win+U`, `Win++` | Tela, Acessibilidade, Lupa |
| `Win+Espaço` | Trocar o idioma do teclado |

As capturas são copiadas e também salvas em **Imagens → Screenshots**. O histórico do `Win+V` guarda até 25 itens, só na memória: some ao sair da conta, e senhas copiadas de um gerenciador de senhas ficam de fora.

![Todas as janelas abertas](../assets/windows.png)

### Dividir a tela

- **Arraste a janela para um lado ou um canto.** Ela ocupa aquela parte, e as outras janelas aparecem no espaço livre para você escolher a que vai ali. `Esc` ou um clique fora dispensa.
- **Arraste até o alto da tela** e solte sobre uma das divisões que aparecem. Elas aparecem também com `Win+Z` e com o ponteiro parado no botão verde de maximizar.
- **Mude o tamanho de uma e a vizinha acompanha:** arraste a borda entre as duas.
- **Sacuda a janela** pela barra de título para minimizar as outras; sacuda de novo para trazer de volta.

![Escolha da janela para o outro lado](../assets/snap.png)

O **Editor do Registro** abre com `Win+R` e `regedit`.

Em uma **máquina virtual**, o computador de fora pode ficar com algumas teclas. No VMware, use `Ctrl+Alt+Insert` no lugar de `Ctrl+Alt+Del`; `Win+L` bloqueia o computador de fora.

## Programas

| Programa | Padrão para | Origem |
|---|---|---|
| Firefox | http, https, HTML e PDF | mozilla.org |
| OnlyOffice | Documentos; salva em `.docx`, `.xlsx`, `.pptx` | github.com/ONLYOFFICE |
| Media Player Classic (MPC-HC) | Áudio e vídeo | github.com/clsid2/mpc-hc |
| Orbit Explorer | Pastas e discos | github.com/danny19862025/orbit-file-manager |
| WhatsApp | Mensagens e chamadas | web.whatsapp.com, no Firefox do sistema |
| Logseq Note | Anotações, diários e páginas ligadas entre si | github.com/logseq/logseq |
| Fotos | `.png`, `.jpg`, `.bmp`, `.gif`, `.tif`, `.ico` | Parte do RVW OS |
| WinRVW | `.rar`, `.zip`, `.7z`, `.tar`, `.gz` | Parte do RVW OS |
| Google Drive | Os seus arquivos do Google como um disco | dl.google.com |
| Antigravity CLI | Inteligência artificial no Terminal, com o comando `agy` | github.com/google-antigravity |
| Google Antigravity (opcional) | Inteligência artificial; entre com a conta Google | antigravity.google |

As bibliotecas que muitos programas pedem também entram sozinhas: Visual C++, .NET pelo Wine Mono, codecs do FFmpeg e PowerShell 7. O Google Drive, o Visual C++ e o Wine Mono são baixados do fabricante na primeira conexão com a internet; o resto já vem na ISO. A digitação em japonês é instalada só quando o idioma do sistema é o japonês. Cada pacote é conferido pela assinatura digital ou pelo SHA-256 antes de instalar.

**Orbit Explorer.** É o explorador de arquivos. Abre com `Win+E`, pelo ícone na Dock, por **Este Computador**, pela Lixeira e por qualquer pasta. Cada pasta nova abre em uma aba da mesma janela. Em computadores com 3 GB de memória ou mais, ele já fica pronto desde a entrada no sistema, e a janela abre na hora; fechar a janela só a esconde. Para desligar isso, use **Configurações → Aplicativos → Inicialização**.

- `Espaço` mostra o arquivo sem abrir, `Ctrl+T` abre uma aba, `Ctrl+\` divide a janela, `Ctrl+K` pesquisa em todos os discos e `Ctrl+H` mostra os itens ocultos.
- No botão direito estão o antivírus, o WinRVW e **Mais opções do sistema**, com os comandos dos programas instalados e, em um disco, **Formatar**.
- **Exibir** troca entre grade, detalhes, colunas e árvore. A **Área de espera** guarda arquivos de várias pastas para soltar todos de uma vez.
- O tema segue o do sistema. Outros temas e pacotes de ícones estão na engrenagem.
- Ele é atualizado junto com o RVW OS.

Ele é o único explorador do sistema: Este Computador, o Painel de Controle, as conexões de rede, as fontes, as impressoras, as ferramentas administrativas, os arquivos ZIP e a pesquisa (`Win+F`) abrem nele. Só as janelas de abrir e salvar arquivos dos programas continuam sendo as do sistema.

![Orbit](../assets/orbit.png)

**Antigravity CLI.** Abra o Terminal, entre na pasta do seu projeto e digite `agy`. No primeiro uso ele abre o Firefox para você entrar com a conta Google. `agy --help` mostra os comandos. O programa fica em `%LOCALAPPDATA%\agy\bin` e se atualiza sozinho.

**Logseq Note.** É o Logseq com o nome e o ícone de bloco de notas do RVW OS, e o único programa de texto do sistema. Escreva em tópicos, ligue uma página à outra com `[[nome]]` e use o diário do dia. Ele se atualiza sozinho. A versão 2 do Logseq ainda é chamada de beta por quem a faz: exporte de vez em quando o que for importante.

O Logseq guarda tudo nas páginas dele e não abre arquivos soltos. Por isso, dois cliques em um `.txt`, `.ini` ou `.log` abrem uma janela simples de texto, com localizar e substituir, zoom e impressão. Ela mantém a codificação e o fim de linha do arquivo.

![Janela de texto](../assets/note.png)

**WhatsApp.** É o WhatsApp Web em uma janela própria, com botão na Dock e sem barra de navegador. Para entrar, abra o WhatsApp no celular, toque em **Aparelhos conectados → Conectar um aparelho** e aponte para o código da tela. Os recursos são os que o WhatsApp oferece na web para o Firefox. O programa para Windows da empresa só é distribuído pela Microsoft Store, que o RVW OS não tem; este aqui não é feito nem mantido pelo WhatsApp. O ícone vem do próprio site, na primeira conexão com a internet.

**Fotos.** Abre as imagens com dois cliques. As setas passam para as outras da pasta, a roda do mouse dá zoom, `Ctrl+R` gira, `Ctrl+E` edita no Paint, `Del` manda para a Lixeira, `F5` faz a apresentação e `F11` usa a tela cheia.

![Fotos](../assets/photos.png)

**WinRVW.** O compactador do RVW OS segue a organização do WinRAR: lista de arquivos, barra com Adicionar, Extrair, Testar, Ver, Excluir, Localizar e Informações, e os mesmos comandos no botão direito do Orbit.

- Abre `.rar`, `.zip`, `.7z`, `.tar`, `.gz`, `.bz2`, `.xz`, `.iso`, `.cab` e outros.
- Cria `.7z`, `.zip`, `.tar`, `.gz` e `.xz`, com senha, divisão em partes e arquivo que se extrai sozinho.
- Não cria `.rar`: a licença desse formato só permite isso ao WinRAR. Se precisar, instale o WinRAR de rarlab.com.

![WinRVW](../assets/winrvw.png)

## Terminal

O Terminal abre no PowerShell 7 e entende os dois jeitos de escrever:

| Quero | Windows | Linux |
|---|---|---|
| Limpar a tela | `cls` | `clear` |
| Ver os arquivos | `dir` | `ls -la` |
| Ler um arquivo | `type nota.txt` | `cat nota.txt` |
| Procurar um texto | `findstr erro log.txt` | `grep -i erro log.txt` |

- **Abas:** `Ctrl+Shift+T` abre outra e `Ctrl+Shift+W` fecha. A seta ao lado do `+` escolhe entre PowerShell, Prompt de Comando e Linux.
- **Administrador:** clique com o botão direito no ícone e escolha **Executar como administrador**.
- **Aparência e atalhos:** abra **Configurações** no menu da seta.

A aba **Linux** é um shell leve (BusyBox) com mais de cem comandos sobre os seus próprios arquivos. Para um Linux completo, com `apt`, veja a parte seguinte.

O `winget` também funciona, no Terminal e no Prompt: `winget search vlc`, `winget install VideoLAN.VLC`, `winget upgrade --all`. É outro nome do `lntget`, o gerenciador de pacotes do sistema, que usa o mesmo catálogo.

![Terminal](../assets/terminal.png)

## Linux e Docker

```powershell
wsl --install            # instala o Ubuntu; ele pede um usuário e uma senha
wsl                      # abre o Linux na pasta atual
wsl ls -la               # roda um comando e volta
wsl --install docker     # instala o Docker
docker run --rm --network host hello-world
```

O Linux e o Docker são baixados na hora: é preciso internet. Os programas do Linux rodam dentro do próprio RVW OS, sem máquina virtual. `wsl --shutdown` encerra tudo.

O que já funciona no Docker: `run`, `build`, `exec`, `logs`, `ps` e `stop`, com imagens Linux de 64 bits.

O que ainda não funciona:

- redes próprias e `-p`: use sempre `--network host`; a porta do programa fica aberta no computador;
- limites de memória e de processador;
- Docker Desktop, que depende da virtualização do Windows;
- as imagens ocupam mais espaço que no Linux, porque as camadas são copiadas.

![Docker no Terminal](../assets/linux.png)

## Conta do Google

É opcional. No primeiro uso escolha **Entrar com o Google**, ou abra **Configurações → Contas → Conta do Google** quando quiser. A página do Google abre no Firefox; depois de escolher a conta, volte ao RVW OS.

- O seu nome e a sua foto aparecem no menu Iniciar e em Configurações.
- A janela da conta oferece o Google Drive (veja abaixo), o Antigravity e o KDE Connect, que troca notificações, arquivos e texto copiado com o celular Android.
- A conta do computador continua sendo local: você entra mesmo sem internet.
- O RVW OS pede só nome, e-mail e foto, não vê a senha e não guarda chave de acesso. **Desconectar** apaga o que ficou no computador.

![Conta local ou Google](../assets/google.png)

### Google Drive no Orbit Explorer

O RVW OS instala o **programa oficial do Google Drive**, baixado do Google na primeira conexão com a internet. Ele fica no menu Iniciar.

1. Abra o **Google Drive** pelo menu, ou pela janela da conta.
2. Clique em **Iniciar** e em **Fazer login**. O Firefox abre a página do Google; se a sua conta já estiver aberta nele, basta escolhê-la.
3. O Drive aparece como um disco no Orbit Explorer, normalmente `G:`, e volta sozinho cada vez que você entra no computador.

- O programa se atualiza sozinho, pelo próprio Google.
- A conta do RVW OS e a do Google Drive são logins separados: por segurança, um programa não recebe o login do outro.
- Ele traz junto o WebView2, uma peça da Microsoft que desenha as janelas dele. Não é um navegador: o Firefox continua sendo o único.
- Para tirar, use **Configurações → Aplicativos**.

![Google Drive](../assets/drive.png)

## Antivírus

O antivírus já vem instalado e ligado; não há nada para configurar. Na primeira conexão com a internet ele baixa as vacinas sozinho, o que leva alguns minutos. Depois disso:

- atualiza as vacinas a cada 6 horas;
- troca o próprio motor quando a Cisco publica uma versão nova, depois de conferir a assinatura e testar a detecção;
- verifica os arquivos novos em **Downloads** e na **Área de Trabalho**;
- verifica pen drives e cartões quando são conectados;
- verifica um programa que veio da internet ou de um pen drive **antes de abrir**, e pergunta se você confia nele quando não tem assinatura digital;
- avisa quando um programa finge ser documento, como `boleto.pdf.exe`;
- verifica a sua pasta de usuário uma vez por semana, em segundo plano;
- isola as ameaças na quarentena e avisa na tela.

O **escudo ao lado do relógio** mostra o estado: com um visto, protegido; vazio, baixando as vacinas; com um aviso, desligado. Clique nele para abrir o antivírus.

Para verificar algo na hora, clique com o botão direito no arquivo, pasta ou disco e escolha **Verificar se há vírus**. Ou abra **Antivírus** no menu Iniciar:

- **Verificar:** verificação rápida, seus arquivos ou o computador inteiro. Ou marque você mesmo pastas, discos e programas instalados e clique em **Verificar os marcados**.
- **Quarentena:** o que foi isolado. Dá para apagar ou devolver ao lugar de antes.
- **Histórico:** o que foi verificado e encontrado.
- **Configurações:** ligue ou desligue cada proteção, escolha entre isolar sozinho ou perguntar antes, quando fazer a verificação programada e o que ignorar.

![Antivírus](../assets/antivirus.png)

![Escolher o que verificar](../assets/antivirus-scan.png)

**Se um arquivo bom for isolado:** abra **Quarentena** e clique em **Devolver**. Ele volta para o lugar de antes e deixa de ser verificado.

**O que ele não faz:** o motor é o [ClamAV](https://www.clamav.net), livre e mantido pela Cisco. Ele reconhece ameaças conhecidas. Não vigia o que um programa faz depois de aberto, nem filtra sites, como alguns antivírus pagos. Continue desconfiando de anexos e links.

## Atualizar

**Configurações → Atualização do RVW OS → Verificar.** O sistema lê `lntupdate.json` na versão mais recente das [Releases](https://github.com/rvwierzba/RVW-OS/releases), baixa o pacote, confere o SHA-256 e instala mantendo seus arquivos e programas.

**Programas:** uma vez por dia o sistema procura versões novas no site de cada fabricante e instala em segundo plano. Para desligar, use a mesma tela.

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

O resultado é `output-Clang-amd64-release/LiberNT.iso`, sem os programas. Para a ISO completa:

```bash
python3 scripts/rvw/bundle.py --out pacotes
cmake -DBUNDLED_PACKAGES=$PWD/pacotes output-Clang-amd64-release
ninja -C output-Clang-amd64-release rvwiso     # RVW-OS.iso
```

O login do Google só entra se você indicar o arquivo JSON do cliente OAuth: `-DGOOGLE_CLIENT_FILE=/caminho/cliente.json`. Esse arquivo não vai para o repositório.

 Os nomes internos dos alvos, das DLLs e das pastas continuam os do LiberNT: mudá-los quebraria a compatibilidade e a sincronização de correções.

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
| Terminal | `base/applications/terminal`; comandos do Linux em `submodules/busybox-payload.cmake` e `profile.ps1` | alvo `terminal` |
| Linux e Docker | `subsystems/linux/lxcore`; comando `wsl` em `subsystems/linux/wsl` | alvos `lxcore` e `wsl` |
| Antivírus | `base/applications/rvwguard`; versão do motor em `submodules/clamav-payload.cmake` | alvo `rvwguard` |
| Explorador de arquivos | versão do Orbit em `submodules/orbit-payload.cmake`; botões, tema, traduções e pastas do sistema (`places.cs`) em `base/applications/orbit` | `build.sh` dessa pasta e alvo `liberntiso` |
| Fotos | `base/applications/rvwphotos` | alvo `rvwphotos` |
| WinRVW | `base/applications/winrvw`; versão do motor em `submodules/7zip-payload.cmake` | alvo `winrvw` |
| Conta do Google e Drive | `base/applications/rvwaccount`; o programa do Drive em `base/setup/libernt/oobeapps.inf` | alvo `rvwaccount` |
| Boas-vindas | `base/applications/rvwwelcome` | alvo `rvwwelcome` |
| Ícones da bandeja | `media/graphics/tray-icons/render-tray-icons.py` | Rode o script |
| Servidor de atualização | `base/setup/libernt/lntupdate.inf` | arquivo de texto |
| Traduções | `lang/<idioma>.rc` de cada módulo | `python3 scripts/rvw/i18n_check.py` |
| Esta página do projeto | `docs/template.html` e `docs/texts` | `python3 docs/build.py` |

### Idiomas

Inglês (`en-US`) é a referência; português (`pt-BR`) e espanhol (`es-ES`) acompanham sempre. Uma string que falta aparece vazia na tela, então todo texto novo entra nos três arquivos. `i18n_check.py` acusa o que falta e `%s` ou `%d` trocados; `--all` inclui os módulos secundários, ainda parciais.

## Publicar uma versão

1. Faça push ou merge na `master`.
2. O workflow **Release** compila a ISO, soma 1 ao número (1.0.0 → 1.0.1) e publica a versão. Mudanças só em documentação não geram versão.
3. O botão de download e os computadores instalados passam a usar a versão nova.

**Login do Google na versão publicada:** em **Settings → Secrets and variables → Actions**, crie o segredo `RVW_GOOGLE_CLIENT` com o conteúdo do arquivo JSON do cliente OAuth. Sem ele a versão sai sem esse login.

Para escolher o número: **Actions → Release → Run workflow**. Se a compilação falhar, nada é publicado.

## Trazer correções do LiberNT

Toda segunda-feira o workflow **Upstream fixes** procura commits de segurança no LiberNT e abre um pull request com os que se aplicam sem conflito e com as versões novas dos programas da ISO. Os conflitantes ficam listados no texto. Para aceitar, basta o merge: a versão nova sai sozinha.

`python3 scripts/rvw/rebrand.py` reaplica o nome RVW OS nos textos que vierem com o nome antigo.
