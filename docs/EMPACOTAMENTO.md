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
fluxo e anexa o `.deb`, o fonte completo e `SHA256SUMS` depois da validação.

Antes de publicar, ensaie no branch da versão, já com o commit de versão:

```bash
gh workflow run pacote-deb.yml --ref <branch>
```

É a mesma compilação, a mesma suíte e o mesmo teste de instalação no Ubuntu
limpo, sem publicar nada; só o passo de anexar à release fica de fora. Na
0.3.0, o teste de instalação pegou um travamento só depois de a release estar
publicada, e a versão ficou sem pacote. Na 0.4.0, o ensaio passou antes do
merge, e a release saiu de primeira.
Para gerar uma revisão de uma release existente, execute o workflow na
`main` pelo menu **Actions → Pacote para Kubuntu → Run workflow**. Baixe o
artefato `surr-kubuntu-amd64` da execução e use os arquivos verificados
para atualizar a release correspondente.

Para conferir um download, salve o `.deb` e `SHA256SUMS` na mesma pasta.
O segundo comando confere a atestação assinada pelo GitHub Actions e mostra
qual commit gerou o arquivo.

```bash
sha256sum --check --ignore-missing SHA256SUMS
gh attestation verify surr_0.8.1-1_amd64.deb --repo DanielFreitasDev/surr
```
