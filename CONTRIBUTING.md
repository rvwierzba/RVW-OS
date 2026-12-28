# Contribuir com o RVW OS

**Português** · [English](#contributing-to-rvw-os)

Relatos de erro, traduções, testes e código são bem-vindos.

**Relatar um erro.** Abra uma [issue](https://github.com/rvwierzba/RVW-OS/issues) com a versão do RVW OS, o computador ou a máquina virtual, os passos e o que apareceu na tela. Se o sistema travou, anexe `C:\lastboot.log`.

**Traduzir.** Edite `lang/pt-BR.rc`, `lang/en-US.rc` ou `lang/es-ES.rc` do módulo e rode `python3 scripts/rvw/i18n_check.py`.

**Enviar código.**

1. Crie uma branch a partir da `master`.
2. Mude só o necessário, um assunto por pull request, seguindo o [AGENTS.md](AGENTS.md) e o [estilo de código](CODING_STYLE.md).
3. Compile a ISO e teste numa máquina virtual. O [manual](docs/manual/pt.md#compilar) mostra como.
4. Abra o pull request contra a `master` e diga o que testou.

O merge na `master` publica uma versão nova para todos os computadores. Por isso kernel, drivers e números de versão só mudam com autorização do dono do projeto.

**Licença.** Você mantém os direitos do que escreve, e o código entra sob a licença do arquivo (GPL 3.0 nos novos). Arquivos novos levam o cabeçalho mostrado no AGENTS.md. Nunca use código vazado da Microsoft nem copie código GPL do Linux: a contribuição será recusada. Se usou ferramentas de IA, diga quais e no quê.

---

# Contributing to RVW OS

Bug reports, translations, tests and code are welcome, in Portuguese, English or Spanish.

**Report a bug.** Open an [issue](https://github.com/rvwierzba/RVW-OS/issues) with the RVW OS version, the computer or virtual machine, the steps and what appeared on screen. If the system froze, attach `C:\lastboot.log`.

**Translate.** Edit `lang/pt-BR.rc`, `lang/en-US.rc` or `lang/es-ES.rc` of the module and run `python3 scripts/rvw/i18n_check.py`.

**Send code.**

1. Create a branch from `master`.
2. Change only what is needed, one subject per pull request, following [AGENTS.md](AGENTS.md) and the [coding style](CODING_STYLE.md).
3. Build the ISO and test it in a virtual machine. The [manual](docs/manual/en.md#build) shows how.
4. Open the pull request against `master` and say what you tested.

A merge into `master` publishes a new version to every computer, so the kernel, the drivers and the version numbers change only with the owner's authorisation.

**Licence.** You keep the rights to what you write, and the code enters under the licence of its file (GPL 3.0 for new ones). New files carry the header shown in AGENTS.md. Never use leaked Microsoft code or copy GPL code from Linux: the contribution will be refused. If you used AI tools, say which and for what.
