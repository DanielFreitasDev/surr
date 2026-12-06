"""Checks the size and balance of a training set before training.

    python3 -I balance.py <set folder or train.jsonl> [more sets...]

For the examples of the "dictation" prompt, it shows:

- the size of the speech (median word count and the share with at most 12),
  next to the size of the inputs in `tools/eval/dictation.json` and
  `dictation-dev.json`. `dictation-test.json` is left out on purpose: nobody
  looks at it before the final measurement;
- for each spoken command, how many examples convert it (the expression is in
  the speech and the symbol is in the output) and how many talk about the
  symbol as a word (its name is in the output: "ponto de exclamação",
  "aspas", "parênteses"; text about parentheses says "parênteses demais",
  without the "abre").

The validation loss flags neither imbalance, because it is measured on data
with the same imbalance. In r2, the speech had a median of 36 words against 9
in the cases, and "ponto de exclamação" stayed a word in 162 examples and
became "!" in only 73 (docs/learning/gotcha-training-data-balance.md).

The counts are approximate: the output may have the symbol for another reason
(a list has line breaks without a spoken "nova linha"). No ratio limit is
enforced, because the rounds did not show one: r2 got parentheses right with
70 commands against 119 words.

The stored examples keep their Portuguese keys (`prompt`, `entrada`, `saida`),
and the commands below are the Portuguese expressions people dictate.
"""
import json
import pathlib
import statistics
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import surr_common as sc  # noqa: E402

# (what is dictated, the symbol it becomes, the symbol's name when it is the subject)
COMMANDS = (
    ("ponto de interrogação", "?", "ponto de interrogação"),
    ("ponto de exclamação", "!", "ponto de exclamação"),
    ("abre aspas", '"', "aspas"),
    ("abre parênteses", "(", "parênteses"),
    ("nova linha", "\n", "nova linha"),
)


def size_summary(word_counts):
    short = sum(n <= 12 for n in word_counts)
    return (f"median of {statistics.median(word_counts):g} words, "
            f"{short} of {len(word_counts)} ({100 * short / len(word_counts):.1f}%) with up to 12")


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    case_sizes = []
    for name in ("dictation.json", "dictation-dev.json"):
        data = json.load(open(sc.ROOT / "tools/eval" / name, encoding="utf-8"))
        case_sizes += [len(c["input"].split()) for c in data["cases"]]
    print(f"cases of dictation.json + dictation-dev.json: {size_summary(case_sizes)}")
    for arg in sys.argv[1:]:
        path = pathlib.Path(arg)
        if path.is_dir():
            path = path / "treino.jsonl"
        examples = [json.loads(line) for line in open(path, encoding="utf-8")]
        dictation = [e for e in examples if sc.canonical_prompt_id(e["prompt"]) == "dictation"]
        print(f"\n{path}: {len(examples)} examples, {len(dictation)} of the dictation prompt")
        print(f"  speech: {size_summary([len(e['entrada'].split()) for e in dictation])}")
        for expr, symbol, name in COMMANDS:
            as_command = sum(expr in e["entrada"].lower() and symbol in e["saida"] for e in dictation)
            as_word = sum(name in e["saida"].lower() for e in dictation)
            ratio = f"{as_command / as_word:.1f} to 1" if as_word else "no example as a word"
            print(f"  {expr}: becomes {symbol!r} in {as_command}; \"{name}\" as a word in {as_word} ({ratio})")


if __name__ == "__main__":
    main()
