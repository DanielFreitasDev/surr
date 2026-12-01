---
name: O teste do pacote roda sem o tema do KDE e com outra fonte
description: o contêiner do CI não tem plasma-integration nem Noto; teclas padrão e medidas de texto mudam. Como reproduzir aqui com Docker.
type: project
category: gotcha
date: 2026-12-01
---
O teste de instalação do workflow **Pacote para Kubuntu** roda o
`surr-snapshot` num Ubuntu 26.04 limpo. Lá ele instala só as dependências do
`.deb` e roda com `--no-install-recommends` e `QT_QUICK_BACKEND=software`.
Esse ambiente não é a sessão daqui, e o que passa aqui pode falhar lá.

**Problema/Contexto:** duas diferenças apareceram na 0.3.0.
- **Sem o tema de plataforma do KDE** (plasma-integration), a tecla padrão
  `StandardKey.Find` tem mais de uma combinação. Um `Shortcut { sequence: … }`
  avisa "Only binding to one of multiple key bindings" no log, e o aviso
  derruba o check do instantâneo. Use `sequences: [StandardKey.Find]`.
- **Fonte DejaVu Sans, não Noto Sans.** A largura do texto muda, as quebras de
  linha mudam, e um laço de layout que nunca aparecia aqui travou a página
  Aplicativo (`bug-barra-de-rolagem-travava-a-janela.md`).

**Como reproduzir aqui** (sem compilar o pacote): uma imagem igual à do CI,
com as dependências trazidas pelo `.deb` publicado e o `surr-snapshot`
compilado aqui montado por cima.
1. `gh release download v0.2.1 --pattern 'surr_*_amd64.deb'`
2. O Dockerfile:
   - copia o `ca-certificates.crt` da máquina e configura o APT para o
     espelho HTTPS, como no workflow;
   - parte de `ubuntu:26.04@sha256:d66b366d…`;
   - instala o `.deb`, mais as bibliotecas que a versão nova pedir.
3. Rode `docker run --init --rm -v <bin>:/saida:ro <imagem>` com
   `QT_QUICK_BACKEND=software` e `/saida/surr-snapshot /tmp/j --exemplos`.

Para travamento, o `gdb -p <pid> -batch -ex "thread 1" -ex bt` dentro do
contêiner (com `--cap-add=SYS_PTRACE`) mostra onde a thread principal está.

**Por que importa:** o CI é o único lugar onde o `.deb` é testado sem a sessão
do Plasma. Falha lá impede a release de ganhar os arquivos, e tentar adivinhar
de longe custa um ciclo de 20 minutos por tentativa.

**Evidência:** run 46711330712 do workflow (0.3.0) falhou nos dois pontos. A
imagem montada assim reproduziu os dois (`historico` rc 1 pelo aviso,
`aplicativo` rc 124) e confirmou a correção (10 páginas em 9 s, sem aviso), em
2026-12-01.
