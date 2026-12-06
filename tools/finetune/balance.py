"""Confere o tamanho e o equilíbrio de um conjunto de treino antes de treinar.

    python3 -I balance.py <pasta do conjunto ou treino.jsonl> [mais conjuntos...]

Para os exemplos do prompt "ditado", mostra:

- o tamanho da fala (mediana de palavras e fração com até 12), ao lado do
  tamanho das entradas de `tools/eval/dictation.json` e `dictation-dev.json`. O
  `dictation-test.json` fica de fora de propósito: ninguém olha para ele antes
  da medição final;
- para cada comando falado, quantos exemplos o convertem (a expressão está
  na fala e o sinal, na saída) e quantos falam do sinal como palavra (o nome
  dele está na saída: "ponto de exclamação", "aspas", "parênteses"; o texto
  que fala de parênteses diz "parênteses demais", sem o "abre").

A perda de validação não acusa nenhum dos dois desequilíbrios, porque é
medida sobre dados com o mesmo desequilíbrio. No r2, a fala tinha mediana de
36 palavras contra 9 nos casos, e "ponto de exclamação" ficou como palavra
em 162 exemplos e virou "!" em só 73
(docs/learning/gotcha-training-data-balance.md).

As contagens são aproximadas: a saída pode ter o sinal por outro motivo
(uma lista tem quebras de linha sem "nova linha" ditado). Nenhum limite de
proporção é imposto, porque as rodadas não mostraram um: o r2 acertou
parênteses com 70 comandos contra 119 palavras.
"""
import json
import pathlib
import statistics
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
# (o que se dita, o sinal que vira, o nome do sinal quando ele é assunto)
COMANDOS = (
    ("ponto de interrogação", "?", "ponto de interrogação"),
    ("ponto de exclamação", "!", "ponto de exclamação"),
    ("abre aspas", '"', "aspas"),
    ("abre parênteses", "(", "parênteses"),
    ("nova linha", "\n", "nova linha"),
)


def tamanho(palavras):
    curtos = sum(n <= 12 for n in palavras)
    return (f"mediana de {statistics.median(palavras):g} palavras, "
            f"{curtos} de {len(palavras)} ({100 * curtos / len(palavras):.1f}%) com até 12")


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    casos = []
    for nome in ("dictation.json", "dictation-dev.json"):
        dados = json.load(open(RAIZ / "tools/eval" / nome, encoding="utf-8"))
        casos += [len(c["input"].split()) for c in dados["cases"]]
    print(f"casos de dictation.json + dictation-dev.json: {tamanho(casos)}")
    for arg in sys.argv[1:]:
        p = pathlib.Path(arg)
        if p.is_dir():
            p = p / "treino.jsonl"
        exemplos = [json.loads(linha) for linha in open(p, encoding="utf-8")]
        ditado = [e for e in exemplos if e["prompt"] == "ditado"]
        print(f"\n{p}: {len(exemplos)} exemplos, {len(ditado)} do prompt ditado")
        print(f"  fala: {tamanho([len(e['entrada'].split()) for e in ditado])}")
        for expr, sinal, nome in COMANDOS:
            comando = sum(expr in e["entrada"].lower() and sinal in e["saida"] for e in ditado)
            palavra = sum(nome in e["saida"].lower() for e in ditado)
            razao = f"{comando / palavra:.1f} para 1" if palavra else "sem exemplo como palavra"
            print(f"  {expr}: vira {sinal!r} em {comando}; \"{nome}\" como palavra em {palavra} ({razao})")


if __name__ == "__main__":
    main()
