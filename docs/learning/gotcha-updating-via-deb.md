---
name: Atualizar o surr pelo .deb
description: o .deb novo instalado por cima atualiza no lugar (0.8.0 → 0.8.1 provado num Ubuntu 26.04 limpo); a mesma versão não reinstala, a anterior pede confirmação e o processo aberto segue no binário antigo até reiniciar.
type: project
category: gotcha
date: 2026-12-03
---
Atualizar é instalar o `.deb` novo por cima (`sudo apt install ./surr_<versão>-1_amd64.deb`):
o APT troca os arquivos do pacote `surr` pelos da versão maior. Nada atualiza
sozinho, e o que já está aberto continua na versão antiga até reiniciar.
Desde a 0.9, o próprio surr faz isso numa transação, a partir de um pedido
da pessoa (`decision-self-update-transaction.md`); o caminho à mão
continua valendo, e é o da 0.8 para a 0.9.

**Problema/Contexto:** o workflow do pacote testa instalar e remover num Ubuntu
limpo, nunca atualizar de uma release para a seguinte. Em 2026-12-03 a pergunta
"instalar o .deb novo atualiza?" foi respondida com o teste da Evidência.

**Como aplicar:**
- Versão maior por cima: atualiza (`Unpacking surr (0.8.1-1) over (0.8.0-1)`).
- Mesma versão: `surr is already the newest version`, e nada muda, mesmo que o
  arquivo seja outro. Um `.deb` refeito precisa de revisão nova no
  `debian/changelog` (`docs/PACKAGING.md`).
- Versão menor: o APT marca `DOWNGRADED` e pede confirmação; com `-y`, recusa
  sem `--allow-downgrades`.
- O pacote só grava em `/usr` e não tem scripts de instalação (`dpkg-deb -I`:
  só `control` e `md5sums`). `surrrc`, histórico, KWallet e modelos baixados
  ficam como estão, e nenhum script reinicia o daemon.
- O processo aberto segue no binário antigo: o motor aberto durante a
  atualização ficou com o `/proc/<pid>/exe` em `… (deleted)`. Por leitura do
  código (não executado): o daemon antigo abre a janela por
  `QCoreApplication::applicationFilePath()` e o motor pelo caminho do libexec
  (`EnginePaths`), e misturaria peças de duas versões até reiniciar. Por isso o
  README manda sair pela bandeja antes e abrir o surr depois.
- Ninguém avisa nem baixa a versão nova: o pacote vem de um arquivo, sem
  repositório APT, e o código não consulta as releases (busca por
  `releases/latest` e `api.github.com` em `src/` e `engine/`). O `apt upgrade`
  e o Discover não enxergam o surr.
- Numa máquina com o surr compilado em `~/.local`, o `.deb` só passa a valer
  depois da migração (`gotcha-migrating-from-local-to-package.md`): o `PATH`, o
  lançador de `~/.local/share/applications` e o autostart apontam para
  `~/.local/bin/surr`.

**Evidência:** `ubuntu:26.04` descartável, com os `.deb` da release (SHA-256
conferido). Primeiro, a 0.8.0 (`Surr 0.8.0`) e o motor aberto
(`sleep 600 | surr-engine`). Depois, a 0.8.1 por cima: `1 upgraded`,
`Surr 0.8.1`, o inode do `/usr/bin/surr` trocado e o motor aberto em
`(deleted)`. A 0.8.1 de novo deu `already the newest version`. A 0.8.0 com `-y`
deu `E: Packages were downgraded and -y was used without --allow-downgrades`;
com `--allow-downgrades`, `Surr 0.8.0`. Como o contêiner chegou à internet:
`gotcha-docker-only-reaches-internet-via-proxy.md`.
