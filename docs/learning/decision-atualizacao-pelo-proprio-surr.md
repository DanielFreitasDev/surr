---
name: A atualização pelo próprio surr é uma transação com um ajudante root
description: manifesto assinado na release, ajudante root mínimo pelo pkexec que confere tudo de novo, supervisor que só confirma com a versão nova de pé, volta automática e diário com recuperação no boot; PackageKit, repositório APT e instalação A/B no ~/.local descartados.
type: project
category: decision
date: 2026-12-03
updated: 2026-12-04
---
O surr 0.9 se atualiza pelo próprio `.deb`: avisa, deixa a pessoa decidir e
instala numa transação que volta sozinha à versão anterior em qualquer falha.
A segurança mora na assinatura; a atomicidade, no protocolo e no diário.

**Problema/Contexto:** o pedido do Daniel (2026-12-03) exigia instalar "de
forma segura, íntegra e atômica": concluída só com tudo certo, volta automática
em erro ou interrupção, dados preservados e "atualizado" só depois de conferir
que a versão nova funciona. Instalar um `.deb` exige root.

**Decisão:** três processos (desenho completo em `docs/ARQUITETURA.md`):
daemon (verifica e baixa a nova e a da volta), supervisor `surr
--update-apply` (nasce do binário antigo, troca o daemon, confere e decide) e
ajudante root `surr-update-helper` (pkexec, só `Qt6::Core`, confere assinatura,
SHA-256, campos e versões do lado do root, instala, confirma ou volta). O
padrão de toda dúvida é voltar; o diário em `/var/lib/surr/atualizacao/` deixa
a unidade de boot terminar a volta depois de uma queda de energia.

**Alternativas descartadas:**
- PackageKit `InstallFiles`: o diálogo diz "pacote não confiável" para um
  `.deb` assinado pelo projeto, e a conferência ficaria só do lado do usuário
  (o arquivo pode ser trocado entre a conferência e a instalação); a volta com
  downgrade não é garantida no backend do apt.
- Repositório APT próprio: o Discover e o `apt upgrade` avisariam e
  instalariam sem volta automática nem conferência da versão nova de pé, e o
  pedido era o próprio surr avisar e decidir.
- Instalação A/B no `~/.local` (troca de link, atômica de verdade): brigaria
  com o `.deb` e com o app-id do portal (`gotcha-migrar-do-local-para-o-pacote.md`).

**Como aplicar:** chave, impressão digital e endereço das releases só mudam
pelo `docs/EMPACOTAMENTO.md` (check `atualizacao`); o ajudante não ganha
dependência (check `ajudante-isolado`); correção de empacotamento sai como
release nova, porque a volta precisa do manifesto assinado da versão
instalada. Limite declarado: o dpkg não troca os arquivos num instante só; a
garantia é tudo ou nada com volta, não troca atômica do sistema de arquivos. O Atualizar procura
de novo na hora do clique e instala a mais nova publicada naquele instante
(escolha do Daniel na prova humana). O supervisor confere o PID do daemon que
subiu: processo do `startDetached` não avisa quando morre, e sem isso a volta
esperava o prazo inteiro. Cancelar o diálogo da senha faz o `pkexec` sair com
**127** ("Not authorized"; o polkit anota "This incident has been reported"
no log do sistema), não 126: o supervisor trata os dois como cancelamento.
Até a 0.9.1, entre publicar a release e o CI anexar os arquivos (15 a
17 min), o `releases/latest` apontava para a release sem manifesto: a
verificação dava `not_published` ("ainda não terminou de ser publicada"), sem
notificação, e a seguinte vinha 2 h depois. Desde a 0.9.2 (pedido do
Daniel), a release sai como pré-release, que fica fora do `latest`, e o
workflow só a promove depois de anexar tudo (check `atualizacao`;
`docs/EMPACOTAMENTO.md`). Provado na release 0.9.2: o Surr deste PC
verificou no meio da janela e deu "up-to-date", e o endereço do `latest`
seguiu a promoção uns 2 min depois da API (cache do GitHub).
Prova humana completa em 2026-12-03, neste PC: cinco atualizações
confirmadas, três voltas e um cancelamento, com pacotes de teste
(`docs/plano/0.9-ATUALIZACAO.md`). A primeira de verdade, 0.9.0 → 0.9.1
pelo GitHub e com a chave oficial, em 2026-12-04: 29 s do clique à
confirmação, com o segundo aviso do dia na primeira verificação depois de
12 h; a segunda, 0.9.1 → 0.9.2, também em 29 s.

**Evidência:** plano `docs/plano/0.9-ATUALIZACAO.md` (escolhas do Daniel:
chave no GitHub Actions, senha a cada atualização, verificação a cada 1 h,
aviso no máximo duas vezes por dia); testes `releasemanifest` (58),
`updatehelper` (43, queda simulada em cada etapa), `updatechecker` (39),
`updatesupervisor` (23), `updatemanager` (6), `updaterecovery` (9);
`tools/atualizacao/e2e-ajudante.sh` com 16 cenários como root (apt e dpkg
reais, postinst quebrado, `kill -9` com a versão nova instalada, chaveiro
trocado, `dpkg --audit` limpo em todos), em 2026-12-03. A revisão de contexto limpo (Opus) achou cinco defeitos
importantes, todos na volta, no histórico e no CI, e nenhum que deixasse a
sessão fazer o root instalar algo não assinado; os riscos que ficam estão no
`docs/EMPACOTAMENTO.md`.
