# Pacote para Kubuntu

O binário publicado atende ao Kubuntu 26.04 LTS em amd64 com KDE Plasma 6
no Wayland. O pacote instala o aplicativo em `/usr/bin/surr`, o motor no
`libexec` do KDE e os dados em `/usr/share/surr`. O lançador usa o caminho
absoluto do executável para o portal reconhecer o mesmo app-id da instalação
manual. As instruções de instalação e migração ficam no [README](../README.md).

## Gerar localmente

Use um checkout com os submódulos inicializados ou extraia o arquivo
`surr-<versão do pacote>-fonte.tar.xz` da release. Na raiz do fonte, rode
os comandos abaixo em um Kubuntu 26.04 de desenvolvimento.

```bash
sudo apt update
sudo apt install build-essential dpkg-dev fakeroot
sudo apt build-dep ./
dpkg-buildpackage -b -us -uc
```

O `.deb` sai na pasta acima do fonte. O debhelper executa os testes e usa
`dpkg-shlibdeps` para calcular as dependências das bibliotecas ligadas aos
binários. Os módulos QML, o driver SQLite, o KWallet e os portais são
carregados em tempo de execução e estão declarados em [debian/control](../debian/control).

O primeiro pacote é `0.2.1-1`. O número depois do hífen é a revisão do
empacotamento. Uma correção só de distribuição incrementa essa revisão em
`debian/changelog`. Ao mudar a versão do aplicativo, atualize também a
versão nesse arquivo e recomece a revisão em `1`.

## Validar e publicar

O workflow **Pacote para Kubuntu** compila o arquivo de fonte que será
distribuído, incluindo o submódulo da transcribe.cpp. Em outra imagem Ubuntu
26.04 limpa, instala o binário com `apt-get install --no-install-recommends`.
O teste confere o `Exec` do lançador, compara a versão do aplicativo com a
do pacote e faz o motor distinguir fala de silêncio usando os dados instalados.
O `surr-snapshot` renderiza as páginas de configurações e os estados da cápsula
com essas dependências. Por fim, o workflow testa a remoção pelo APT.
[Teste do pacote](../debian/tests/instalacao) · [Workflow](../.github/workflows/pacote-deb.yml)

Publicar uma nova release com a tag `v<versão do aplicativo>` aciona esse
fluxo e anexa o `.deb`, o fonte completo, `SHA256SUMS`, o manifesto da
atualização `surr-atualizacao.json` e as assinaturas `SHA256SUMS.sig` e
`surr-atualizacao.json.sig`, depois da validação. Desde a 0.9.2, a release
sai como **pré-release**, e o próprio fluxo a promove a mais nova no fim:

```bash
gh release create v<versão> --prerelease --target <commit do merge> \
    --title "surr <versão>" --notes-file <notas>
```

A pré-release fica fora do `releases/latest`, o endereço que os surrs
instalados consultam: nenhum deles enxerga a versão nova antes do pacote, do
manifesto e das assinaturas. O último passo do fluxo (`gh release edit
--prerelease=false --latest`) a torna a mais nova; o endereço
`releases/latest/download/…` passa a servi-la uns 2 min depois da API (cache
do GitHub, medido na 0.9.2) e, até lá, serve a anterior, inteira e assinada.
Se o fluxo falhar antes disso, a release continua pré-release e as
instalações seguem na versão anterior, sem erro; o conserto (rodar de novo,
ou apagar a pré-release e a tag e publicar outra) não tem pressa. Se só a
promoção falhar, rode o mesmo
`gh release edit v<versão> --prerelease=false --latest`.

Até a 0.9.1, a release saía publicada direto, e o `releases/latest` apontava
para ela 15 a 17 min antes dos arquivos. Quem procurasse versões nesse
intervalo recebia 404: a página Aplicativo mostrava "A consulta não deu
certo", com "A versão mais nova ainda não terminou de ser publicada.", e a
próxima verificação vinha 2 h depois. Publicada sem o `--prerelease`, a
release ainda passa por isso, e o fluxo avisa logo no começo.

Antes de publicar, ensaie no branch da versão, já com o commit de versão:

```bash
gh workflow run pacote-deb.yml --ref <branch>
```

É a mesma compilação, a mesma suíte e o mesmo teste de instalação no Ubuntu
limpo, sem publicar nada; só os passos de anexar e de promover a release
ficam de fora. Na 0.3.0, o teste de instalação pegou um travamento só depois
de a release estar publicada, e a versão ficou sem pacote. Na 0.4.0, o ensaio
passou antes do merge, e a release saiu de primeira.
Desde a 0.9, uma correção só de empacotamento sai como **release nova** (a
versão seguinte do aplicativo), e não como revisão trocada dentro de uma
release publicada. A atualização pelo próprio surr precisa do manifesto
assinado da versão instalada para garantir a volta; trocar o `.deb` de uma
release deixaria quem tem a revisão anterior sem esse manifesto, e a
atualização seria recusada antes de começar. O workflow na `main` (**Actions →
Pacote para Kubuntu → Run workflow**) continua servindo de ensaio: gera e
confere tudo, mas o artefato sai sem as assinaturas, que só a release faz.

Para conferir um download, salve o `.deb` e `SHA256SUMS` na mesma pasta.
O segundo comando confere a atestação assinada pelo GitHub Actions e mostra
qual commit gerou o arquivo.

```bash
sha256sum --check --ignore-missing SHA256SUMS
gh attestation verify surr_0.9.2-1_amd64.deb --repo DanielFreitasDev/surr
```

## Assinatura das versões (0.9)

A atualização pelo próprio surr só instala o que a chave do projeto assinou
(desenho em [ARQUITETURA](ARQUITETURA.md), "A atualização é uma transação").

- **A chave.** OpenPGP ed25519, só de assinatura, sem validade, impressão
  digital `5049 8349 6D58 A082 17F4  F005 8CA2 513B B2E4 2AC9`. A parte pública
  mora em `data/chaves/atualizacoes.gpg`, vai no pacote em
  `/usr/share/surr/chaves/`, e a impressão digital fica fixa no binário pelo
  `data/chaves/atualizacoes.fpr` (lido pelo `cmake/SurrUpdate.cmake`). O check
  `atualizacao` do `verificar.sh` confere que os dois dizem a mesma chave.
- **Onde a privada mora.** No secret `SURR_CHAVE_ASSINATURA` do environment
  `assinatura` do GitHub, cuja política de implantação só aceita tags `v*`, e
  numa cópia de segurança do mantenedor, fora do computador. Só o job
  `publicar` declara o environment; um workflow rodando num branch não lê o
  secret.
- **O que o workflow faz.** O `empacotar` gera o manifesto com o
  `tools/atualizacao/manifesto.sh` (entra no `SHA256SUMS` e na atestação) e
  ensaia a assinatura com uma chave descartável, em toda execução. O
  `publicar` importa a chave do secret e assina pelo
  `tools/atualizacao/assinar.sh`, que confere cada assinatura com o chaveiro e
  a impressão digital do repositório: com outra chave no secret, a release
  para antes de anexar qualquer arquivo.
- **Conferir à mão** (a mesma conferência do surr):

  ```bash
  gpgv --keyring ./data/chaves/atualizacoes.gpg SHA256SUMS.sig SHA256SUMS
  gpgv --keyring ./data/chaves/atualizacoes.gpg surr-atualizacao.json.sig surr-atualizacao.json
  ```

- **Trocar a chave** (se a privada vazar ou se perder). Gere a nova; publique
  uma release, assinada pela chave antiga, cujo pacote traga as duas chaves em
  `data/chaves/atualizacoes.gpg` e as duas impressões digitais em
  `atualizacoes.fpr` (a de assinar primeiro); só nas releases seguintes assine
  com a nova e, quando ninguém mais estiver nas versões antigas, retire a
  antiga. Se a privada se perder sem cópia, quem tem o surr instalado precisa
  instalar à mão uma versão com a chave nova. Se ela vazar, publique a
  revogação (`certificado-de-revogacao.rev` da cópia de segurança) e faça a
  troca assim mesmo.
- **Provar o ajudante root** sem tocar no sistema desta máquina:
  `tools/atualizacao/e2e-ajudante.sh` (Ubuntu 26.04 descartável no Docker,
  apt e dpkg de verdade, 16 cenários com pacotes falsos e chave descartável).
- **Riscos aceitos** (revisão de contexto limpo de 2026-12-03):
  - quem consegue criar uma tag `v*` no repositório (o mantenedor, ou um token
    dele vazado) roda o workflow daquela tag com o secret e pode levar a chave.
    É o preço da chave no GitHub Actions. A regra de tags "Tags de versão"
    (ruleset do repositório, desde 2026-12-03) diminui o alcance: só o papel
    de administrador cria, move ou apaga `v*`, e uma tag publicada não muda;
  - o ajudante aceita qualquer versão assinada maior que a instalada, não só a
    mais nova: com a senha ainda lembrada pelo polkit (5 minutos), um processo
    da sessão poderia instalar uma versão intermediária;
  - a recuperação que o supervisor chama na hora, se o ajudante morrer, pode
    pedir a senha de novo; recusada, a volta fica para o boot seguinte;
  - o boot recupera com o ajudante que estiver instalado, que pode ser o da
    versão nova; a volta não depende da chave dele (a soma do `.deb` anterior
    vai para o diário na conferência), mas depende de ele rodar.
