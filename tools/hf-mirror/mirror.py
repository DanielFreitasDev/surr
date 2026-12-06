"""Copies of the catalog's speech models on the project's Hugging Face account.

    P=~/.local/share/surr-finetune/venv/bin/python
    $P -I tools/hf-mirror/mirror.py --account <account> --cache <empty folder>
        [--check-only | --files-only] [--write]

Runs with huggingface_hub (2.x) and a login with write permission
(`hf auth login`). Requested by Daniel in 0.6 (docs/plan/0.6-DOWNLOADS.md): the
models surr downloads must stay downloadable if the origin goes offline, and
each copy has a complete model card.

For each origin repository in the catalog (each model's `origin` field, or
`repository` and `revision` while the catalog still points at the origin):

1. finds each file in a local copy (`--local`, default the surr models folder)
   with the catalog's size and SHA-256; without one, downloads it from the
   origin, at the pinned revision, into `--cache`, and checks it;
2. creates `<account>/<origin name>`, public, and uploads in one commit the
   files, the SHA256SUMS, the origin's page unchanged (`ORIGIN.md`, at the
   pinned revision) and the origin's LICENSE and NOTICE (from the newest
   revision: the pinned one did not have them yet);
3. in a second commit, the model card in English (`README.md`, from
   `pages/<name>.md`, with the `{{…}}` fields filled in and validated by the
   Hub) and its banner (`assets/badge.svg`, from `pages/badge.svg` with the
   data from `pages/badges.json`), and the same page in Brazilian Portuguese
   (`README.pt-BR.md` and `assets/badge.pt-BR.svg`, from `pages/pt-BR/`); a
   language switcher at the top of each links to the other;
4. checks the size and SHA-256 of each file through Hugging Face;
5. with `--write`, points the catalog at the copy (`repository` and
   `revision`, the checked revision) and keeps the origin in `origin`.

Nothing is deleted. Running again only uploads what changed: the Hub discards
an identical file and does not create an empty commit. `--check-only` does only
step 1, without login; `--files-only`, steps 1, 2 and 4.
"""
import argparse
import hashlib
import json
import pathlib
import sys
from xml.sax.saxutils import escape

import yaml
from huggingface_hub import CommitOperationAdd, HfApi, ModelCard, hf_hub_download
from huggingface_hub.errors import RepositoryNotFoundError

ROOT = pathlib.Path(__file__).resolve().parents[2]
CATALOG = ROOT / "src/core/catalog/models.json"
PAGES = pathlib.Path(__file__).resolve().parent / "pages"
PROJECT = "https://github.com/DanielFreitasDev/surr"
# The collection that gathers surr's models on the project account (created
# on 2026-12-02 through the API; the address has a suffix Hugging Face draws).
COLLECTION = "https://huggingface.co/collections/Daniel178452/surr-voice-dictation-6b107df04369ea85b286266e"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while block := f.read(8 << 20):
            h.update(block)
    return h.hexdigest()


def origin(m):
    o = m.get("origin")
    if o:
        return o["repository"], o["revision"]
    return m["repository"], m["revision"]


def groups(catalog):
    """{(origin repository, revision): [models]}, in catalog order."""
    result = {}
    for m in catalog["models"]:
        result.setdefault(origin(m), []).append(m)
    return result


def local_file(m, local_dir, cache, repo, rev):
    """A file with the catalog's size and checksum: the local one or the downloaded one."""
    candidate = local_dir / m["file"]
    if candidate.is_file() and candidate.stat().st_size == m["bytes"]:
        if sha256(candidate) == m["sha256"]:
            return candidate, "local copy"
        print("   %s: the local copy has a different checksum; downloading from the origin" % m["file"])
    dest = cache / repo.replace("/", "__")
    dest.mkdir(parents=True, exist_ok=True)
    downloaded = pathlib.Path(hf_hub_download(repo_id=repo, filename=m["file"], revision=rev, local_dir=dest))
    if downloaded.stat().st_size != m["bytes"] or sha256(downloaded) != m["sha256"]:
        sys.exit("%s: the file downloaded from the origin does not match the catalog" % m["file"])
    return downloaded, "downloaded from the origin"


def origin_text(repo, name, rev, cache):
    """A text file from the origin, at a revision, through the cache folder."""
    dest = cache / ("%s@%s" % (repo.replace("/", "__"), rev[:12]))
    dest.mkdir(parents=True, exist_ok=True)
    path = hf_hub_download(repo_id=repo, filename=name, revision=rev, local_dir=dest)
    return pathlib.Path(path).read_text(encoding="utf-8")


def metadata(text):
    """The YAML at the top of a Hugging Face page, as a dictionary of strings.

    With the BaseLoader, every value stays a string: in PyYAML's YAML 1.1, the
    Norwegian code (`no`) would become `false`, and the Hub rejects the page
    (seen on 2026-12-02 in the validator, with the Whisper language lists).
    """
    if not text.startswith("---\n"):
        return {}
    return yaml.load(text[4:text.index("\n---\n", 4)], Loader=yaml.BaseLoader) or {}


def size(n):
    """As the Hub sidebar shows it (base 1000), with surr's base 1024 in
    parentheses: "886 MB (845 MiB)". Showing only one of the two confused anyone comparing."""
    if n >= 10 ** 9:
        return "%.2f GB (%.2f GiB)" % (n / 1e9, n / (1 << 30))
    return "%d MB (%d MiB)" % (round(n / 1e6), round(n / (1 << 20)))


def quantization(filename):
    return filename.rsplit("-", 1)[1].removesuffix(".gguf")


# What the tool writes into each page, per language. The English page is the
# model card (README.md); the Portuguese one is a plain Markdown file next to it
# (README.pt-BR.md), linked from the language switcher at the top of both.
LOCALES = {
    "en": {
        "pages": PAGES,
        "catalog_translation": None,
        "readme": "README.md",
        "badge": "assets/badge.svg",
        "decimal": ".",
        "table": "| File | Quantization | Size |",
        "sums": "SHA-256 (the same as in `SHA256SUMS`):",
        "notice": "> [!NOTE]\n"
                  "> **Faithful copy, with no changes at all.** The files are those of "
                  "[`{repo}`](https://huggingface.co/{repo}/tree/{rev}), at revision `{short}`, with the same SHA-256. "
                  "The copy exists so [surr]({project}) can keep downloading the model if the origin changes or goes "
                  "offline. The credit goes to whoever trained and whoever converted the model: see **Origin and "
                  "license** at the end of the page.",
        "names_joiner": " or ",
        "in_surr": "1. Install surr: [instructions on GitHub]({project}#-installation) (`.deb` package for Kubuntu).\n"
                   "2. In **Settings → Local models**, in the **Catalog**, click **Download** on {names}. surr 0.6 or "
                   "newer downloads from this repository, checks the SHA-256 and stores the file in "
                   "`~/.local/share/surr/models/`. The download continues with the window closed and resumes where it "
                   "stopped.\n"
                   "3. In **Settings → Transcription**, choose **Local**. In **Local models → Model in use**, choose "
                   "the same model and click **Apply**.\n"
                   "4. Hold **Pause**, speak and release: the text is pasted where the cursor was, and the audio never "
                   "leaves the computer.\n\n"
                   "For an audio or video file, from the terminal:\n\n"
                   "```bash\nsurr --transcribe meeting.mp3 --provider local --model {model} \\\n"
                   "     --language pt --output meeting.srt\n```",
        "download": "With the Hugging Face CLI (`pip install -U huggingface_hub`):\n\n"
                    "```bash\nhf download {repo_id} \\\n{files}  SHA256SUMS --local-dir .\nsha256sum -c SHA256SUMS\n```\n\n"
                    "Or with just `curl`:\n\n```bash\nR=https://huggingface.co/{repo_id}/resolve/main\n{curls}\n"
                    "curl -L -O $R/SHA256SUMS\nsha256sum -c SHA256SUMS --ignore-missing\n```",
        "recording": "3.3 s",
        "hint": "Hold Pause, speak, release.",
        "raw": "RAW TRANSCRIPTION",
        "final": "FINAL TEXT",
    },
    "pt-BR": {
        "pages": PAGES / "pt-BR",
        # The model names as the Portuguese interface shows them.
        "catalog_translation": ROOT / "po/pt_BR/surr.po",
        "readme": "README.pt-BR.md",
        "badge": "assets/badge.pt-BR.svg",
        "decimal": ",",
        "table": "| Arquivo | Quantização | Tamanho |",
        "sums": "SHA-256 (o mesmo do `SHA256SUMS`):",
        "notice": "> [!NOTE]\n"
                  "> **Cópia fiel, sem nenhuma alteração.** Os arquivos são os de "
                  "[`{repo}`](https://huggingface.co/{repo}/tree/{rev}), na revisão `{short}`, com o mesmo SHA-256. "
                  "A cópia existe para o [surr]({project}) continuar baixando o modelo se a origem mudar ou sair do "
                  "ar. O mérito é de quem treinou e de quem converteu o modelo: veja **Origem e licença**, no fim da "
                  "página.",
        "names_joiner": " ou no ",
        "in_surr": "1. Instale o surr: [instruções no GitHub]({project}/blob/main/README.pt-BR.md#-instalação) "
                   "(pacote `.deb` para o Kubuntu).\n"
                   "2. Em **Configurações → Modelos locais**, no **Catálogo**, clique em **Baixar** no {names}. O surr "
                   "0.6 ou mais novo baixa deste repositório, confere o SHA-256 e guarda o arquivo em "
                   "`~/.local/share/surr/models/`. O download continua com a janela fechada e retoma de onde parou.\n"
                   "3. Em **Configurações → Transcrição**, escolha **Local**. Em **Modelos locais → Modelo em uso**, "
                   "escolha o mesmo modelo e clique em **Aplicar**.\n"
                   "4. Segure **Pause**, fale e solte: o texto é colado onde estava o cursor, e o áudio não sai do "
                   "computador.\n\n"
                   "Para um arquivo de áudio ou vídeo, pelo terminal:\n\n"
                   "```bash\nsurr --transcribe reuniao.mp3 --provider local --model {model} \\\n"
                   "     --language pt --output reuniao.srt\n```",
        "download": "Pela CLI do Hugging Face (`pip install -U huggingface_hub`):\n\n"
                    "```bash\nhf download {repo_id} \\\n{files}  SHA256SUMS --local-dir .\nsha256sum -c SHA256SUMS\n```\n\n"
                    "Ou só com o `curl`:\n\n```bash\nR=https://huggingface.co/{repo_id}/resolve/main\n{curls}\n"
                    "curl -L -O $R/SHA256SUMS\nsha256sum -c SHA256SUMS --ignore-missing\n```",
        "recording": "3,3 s",
        "hint": "Segure Pause, fale, solte.",
        "raw": "TRANSCRIÇÃO CRUA",
        "final": "TEXTO PRONTO",
    },
}


def shown_name(name, words):
    """A catalog model name as the interface shows it in the page's language
    (the catalog's display texts are translated at runtime, through the .po)."""
    po = words["catalog_translation"]
    if po is None:
        return name
    key = 'msgid "%s"\nmsgstr "' % name
    text = po.read_text(encoding="utf-8")
    if key not in text:
        return name
    start = text.index(key) + len(key)
    return text[start:text.index('"\n', start)] or name


def page_fields(account, repo_id, repo, rev, models, origin_meta, collection, locale="en"):
    words = LOCALES[locale]
    # The SHA-256 stays out of the table: at 64 characters it overflows the
    # Hub page's narrow column (seen in the 2026-12-02 screenshot).
    rows = [words["table"], "|---|---|---|"]
    for m in models:
        url = "https://huggingface.co/%s/resolve/main/%s?download=true" % (repo_id, m["file"])
        rows.append("| [`%s`](%s) | %s | %s |"
                    % (m["file"], url, quantization(m["file"]), size(m["bytes"]).replace(".", words["decimal"])))
    rows += ["", words["sums"], "", "```text"]
    rows += ["%s  %s" % (m["sha256"], m["file"]) for m in models]
    rows += ["```"]
    languages = origin_meta.get("language") or []
    notice = words["notice"].format(repo=repo, rev=rev, short=rev[:7], project=PROJECT)
    names = words["names_joiner"].join("**%s**" % shown_name(m["name"], words) for m in models)
    in_surr = words["in_surr"].format(project=PROJECT, names=names, model=models[0]["id"])
    download = words["download"].format(
        repo_id=repo_id, files="".join("  %s \\\n" % m["file"] for m in models),
        curls="\n".join("curl -L -O $R/%s" % m["file"] for m in models))
    return {
        "account": account,
        "repo": repo_id,
        "origin": repo,
        "origin_revision": rev,
        "origin_revision_short": rev[:7],
        "languages": "\n".join('  - "%s"' % i for i in languages),
        "n_languages": str(len(languages)),
        "files": "\n".join(rows),
        "copy_notice": notice,
        "in_surr": in_surr,
        "download": download,
        "badge": "https://huggingface.co/%s/resolve/main/%s" % (repo_id, words["badge"]),
        "collection": collection,
    }


def fill(text, fields, where):
    for k, v in fields.items():
        text = text.replace("{{%s}}" % k, v)
    if "{{" in text:
        rest = text[text.index("{{"):][:40]
        sys.exit("%s: field without a value: %s" % (where, rest))
    return text


# The surr capsule recording, as in docs/assets/banner.svg: (x, y, height)
# of each bar and the animation delay.
BARS = [(56, 18, 24, -0.10), (66, 14, 32, -0.30), (76, 10, 40, -0.55), (86, 16, 28, -0.20), (96, 8, 44, -0.70),
          (106, 12, 36, -0.40), (116, 6, 48, -0.95), (126, 12, 36, -0.15), (136, 8, 44, -0.60), (146, 16, 28, -0.35),
          (156, 10, 40, -0.85), (166, 14, 32, -0.25), (176, 18, 24, -0.50), (186, 20, 20, -0.05)]


def right_side(data, words):
    """The capsule recording or, with "before" and "after", the raw transcription and the final text."""
    if "before" not in data:
        bars = "".join('<rect class="bar" x="%d" y="%d" width="5" height="%d" rx="2.5" style="animation-delay:%.2fs"/>'
                         % b for b in BARS)
        return ('<g transform="translate(948 100)">'
                '<rect width="260" height="60" rx="30" fill="#212126" fill-opacity="0.95" stroke="#ffffff" stroke-opacity="0.12"/>'
                '<circle class="dot" cx="34" cy="30" r="6" fill="#e05252"/>'
                '<g fill="url(#bars)">%s</g>'
                '<text x="224" y="36" class="t" font-size="16" text-anchor="middle" fill="#f2f2f4">%s</text></g>\n'
                '  <text x="1078" y="196" class="t" font-size="15" text-anchor="middle" fill="#a9a6c9">'
                '%s</text>' % (bars, escape(words["recording"]), escape(words["hint"])))
    lines = []
    for i, text in enumerate(data["before"]):
        lines.append('<text x="18" y="%d" font-size="15" fill="#c9c6e3">%s</text>' % (52 + 22 * i, escape(text)))
    for i, text in enumerate(data["after"]):
        lines.append('<text x="18" y="%d" font-size="15" fill="#f2f2f4">%s</text>' % (184 + 22 * i, escape(text)))
    return ('<g transform="translate(900 66)" class="t">'
            '<rect width="320" height="96" rx="16" fill="#ffffff" fill-opacity="0.05" stroke="#ffffff" stroke-opacity="0.12"/>'
            '<text x="18" y="27" font-size="12" font-weight="700" letter-spacing="2" fill="#ff8f9b">%s</text>'
            '<path d="M160 104v18m-7-7 7 7 7-7" fill="none" stroke="#b9b2ff" stroke-width="2.5" stroke-linecap="round" '
            'stroke-linejoin="round"/>'
            '<rect y="130" width="320" height="96" rx="16" fill="#1fd1c1" fill-opacity="0.08" stroke="#3fd8c8" '
            'stroke-opacity="0.35"/>'
            '<text x="18" y="159" font-size="12" font-weight="700" letter-spacing="2" fill="#5ce0d2">%s</text>'
            '%s</g>' % (escape(words["raw"]), escape(words["final"]), "".join(lines)))


def banner(name, locale="en"):
    """The banner at the top of the page: the `badge.svg` template with the
    model's data, in English (`badges.json`) or Portuguese (`pt-BR/badges.json`)."""
    words = LOCALES[locale]
    data = json.loads((words["pages"] / "badges.json").read_text(encoding="utf-8"))[name]
    svg = (PAGES / "badge.svg").read_text(encoding="utf-8")
    # Labels with an estimated width: ~8.6 px per character at size 15,
    # semibold (checked in Chromium, which is what draws the page).
    x, svg_groups = 0, []
    for label in data["labels"]:
        width = round(30 + 8.6 * len(label))
        svg_groups.append(
            '<g transform="translate(%d 0)"><rect width="%d" height="32" rx="16" fill="#ffffff" fill-opacity="0.08" '
            'stroke="#ffffff" stroke-opacity="0.14"/><text x="%d" y="21" text-anchor="middle" fill="#d9d5ff">%s</text></g>'
            % (x, width, width // 2, escape(label)))
        x += width + 10
    fields = {k: escape(v) for k, v in data.items() if isinstance(v, str)}
    fields["labels"] = "\n      ".join(svg_groups)
    # The title takes up to ~640 px, so it does not touch the drawing on the right.
    fields["title_size"] = str(min(64, int(640 / (0.58 * len(data["title"])))))
    fields["right"] = right_side(data, words)
    return fill(svg, fields, "badge.svg (%s, %s)" % (name, locale))


def on_hub(api, repo_id):
    """{file: (size, sha256)} of what is already in the copy, and the revision."""
    try:
        info = api.model_info(repo_id, files_metadata=True)
    except RepositoryNotFoundError:
        return {}, None
    files = {}
    for s in info.siblings or []:
        lfs = s.lfs
        files[s.rfilename] = (lfs.size if lfs else s.size, lfs.sha256 if lfs else None)
    return files, info.sha


def write_catalog(catalog, pointers):
    for m in catalog["models"]:
        key = origin(m)
        if key not in pointers:
            continue
        copy_repo, copy_rev = pointers[key]
        new = {}
        for k, v in m.items():
            if k == "origin":
                continue
            if k == "repository":
                v = copy_repo
            elif k == "revision":
                v = copy_rev
            new[k] = v
            if k == "revision":
                new["origin"] = {"repository": key[0], "revision": key[1]}
        m.clear()
        m.update(new)
    CATALOG.write_text(json.dumps(catalog, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--account", required=True, help="Hugging Face account or organization that receives the copies")
    ap.add_argument("--local", type=pathlib.Path, default=pathlib.Path.home() / ".local/share/surr/models",
                    help="folder with local copies of the model files")
    ap.add_argument("--cache", type=pathlib.Path, required=True, help="empty folder for the downloads from the origin")
    ap.add_argument("--write", action="store_true", help="point the catalog at the checked copies")
    ap.add_argument("--collection", default=COLLECTION, help="address of the collection cited in the pages")
    only = ap.add_mutually_exclusive_group()
    only.add_argument("--check-only", action="store_true", help="only step 1, without login and without uploading anything")
    only.add_argument("--files-only", action="store_true", help="upload the files, without the model card")
    a = ap.parse_args()

    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    api = HfApi()
    if not a.check_only:
        me = api.whoami()
        accounts = [me["name"]] + [o["name"] for o in me.get("orgs", [])]
        if a.account not in accounts:
            sys.exit("the login is %s, which cannot write to %s" % (me["name"], a.account))

    pointers = {}
    for (repo, rev), models in groups(catalog).items():
        name = repo.split("/", 1)[1]
        repo_id = "%s/%s" % (a.account, name)
        print("== %s @ %s -> %s" % (repo, rev[:12], repo_id))
        # What the copy already has, with the right size and checksum, needs no
        # local file: updating the page downloads nothing.
        already = {} if a.check_only else on_hub(api, repo_id)[0]
        local = {}
        for m in models:
            if already.get(m["file"]) == (m["bytes"], m["sha256"]):
                print("   %s: already in the copy, checked by the Hub" % m["file"])
                continue
            path, source = local_file(m, a.local, a.cache, repo, rev)
            local[m["file"]] = path
            print("   %s: %s, checksum verified" % (m["file"], source))
        if a.check_only:
            continue

        # Step 2: the files, the origin's page and the license.
        origin_page = origin_text(repo, "README.md", rev, a.cache)
        head = api.model_info(repo).sha
        license_text = origin_text(repo, "LICENSE", head, a.cache)
        notice = origin_text(repo, "NOTICE", head, a.cache)
        sums = "".join("%s  %s\n" % (m["sha256"], m["file"]) for m in models)
        ops = [CommitOperationAdd(path_in_repo="ORIGIN.md", path_or_fileobj=origin_page.encode("utf-8")),
               CommitOperationAdd(path_in_repo="LICENSE", path_or_fileobj=license_text.encode("utf-8")),
               CommitOperationAdd(path_in_repo="NOTICE", path_or_fileobj=notice.encode("utf-8")),
               CommitOperationAdd(path_in_repo="SHA256SUMS", path_or_fileobj=sums.encode("utf-8"))]
        for filename, path in local.items():
            ops.append(CommitOperationAdd(path_in_repo=filename, path_or_fileobj=str(path)))
        api.create_repo(repo_id, repo_type="model", private=False, exist_ok=True)
        api.create_commit(repo_id, operations=ops,
                          commit_message="Copy %s from %s" % (", ".join(m["file"] for m in models), repo),
                          commit_description="Files and origin page at revision %s, unchanged. LICENSE and "
                                             "NOTICE from revision %s of the origin (%s did not have them yet)."
                                             % (rev, head, rev[:12]))

        # Step 3: the model card and the banner, in English (README.md) and in
        # Portuguese (README.pt-BR.md), each linking to the other at the top.
        if not a.files_only:
            ops = []
            for locale, words in LOCALES.items():
                fields = page_fields(a.account, repo_id, repo, rev, models, metadata(origin_page), a.collection,
                                     locale)
                source = words["pages"] / ("%s.md" % name)
                text = fill(source.read_text(encoding="utf-8"), fields, str(source.relative_to(ROOT)))
                if words["readme"] == "README.md":
                    # The same validator as a git push to the Hub: it refuses, for
                    # example, a language code that does not exist.
                    ModelCard(text).validate()
                ops.append(CommitOperationAdd(path_in_repo=words["readme"], path_or_fileobj=text.encode("utf-8")))
                ops.append(CommitOperationAdd(path_in_repo=words["badge"],
                                              path_or_fileobj=banner(name, locale).encode("utf-8")))
            # A distinct message when the page already exists: the history ("Files and
            # versions") shows each change for what it is.
            has_page = "README.md" in on_hub(api, repo_id)[0]
            message = "Update the model card" if has_page else "Write the model card"
            api.create_commit(repo_id, commit_message=message, operations=ops,
                              commit_description="README.md in English and README.pt-BR.md in Brazilian "
                                                 "Portuguese, with their banners.")

        # Step 4: verification by Hugging Face itself.
        already, revision = on_hub(api, repo_id)
        for m in models:
            if already.get(m["file"]) != (m["bytes"], m["sha256"]):
                sys.exit("%s/%s: Hugging Face reports %r, the catalog expects %r"
                         % (repo_id, m["file"], already.get(m["file"]), (m["bytes"], m["sha256"])))
        print("   verified on Hugging Face: revision %s" % revision)
        pointers[(repo, rev)] = (repo_id, revision)

    if a.write and pointers:
        write_catalog(catalog, pointers)
        print("catalog pointed at the copies: %s" % CATALOG.relative_to(ROOT))


if __name__ == "__main__":
    main()
