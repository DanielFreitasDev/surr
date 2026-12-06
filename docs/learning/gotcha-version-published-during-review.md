---
name: The version can leave main while the branch is under review
description: another session published 0.6.0 during the visual refinement; before the PR, check main and gh release list; the branch's version becomes the next minor, and the changelog, metainfo, ACCEPTANCE, mentions and README images change together.
type: project
category: gotcha
date: 2026-12-02
---
Daniel works in several sessions at the same time, in different checkouts. One of
them may publish a version from `main` while another branch, which reserved the
same number, is still under review.

**Problem/Context:** the visual refinement raised the version to 0.6.0 on the
branch. Before the PR, `main` had published v0.6.0 (PR #15, own downloads), with
its own `chore(versao): publica a 0.6.0`. Merging `main` gave conflicts in the
changelog, the metainfo, ACCEPTANCE and the LEARNING index.

**Solution:** the request's rule (the next minor version) decided without asking:
the refinement went out as 0.7.0.

- In the conflicts, the published version stays intact, and the branch's goes on
  top: a new changelog entry, a new `<release>` in the metainfo and the paragraph
  and section of the new version in ACCEPTANCE.
- After the merge, a version commit: CMake, the `.deb` links in the README, the
  PACKAGING example and every mention in the work of the old version.
- The README images are generated again, because the window's sidebar shows the
  version.
- Last, a package dry run again on the final commit.

**How to apply:**

- Before opening the PR for a version, `git fetch` and `gh release list`; repeat
  before the merge, because `main` may move again (here it moved three times).
- To find the mentions, search for the version near the words that cite it
  ("from", "in", "since", "before", "version") and check whose each line is with
  `git blame`: change only what the branch wrote.
- A sentence that became true with the published version stays. Here, "the chips
  disappeared from 0.4 to 0.6" came to hold to the letter.
- Run `verify.sh` on a file of your own
  (`out=$(mktemp "$XDG_RUNTIME_DIR/verify.XXXXXX")`), as AGENTS.md says: the
  other session may be running the same judge.

**Evidence:** `2eef133` (merge of 0.6.0's `main`), `e5e9b9c` (version 0.7.0),
`c762e65` (README images), PR #17 and release v0.7.0 (2026-12-02).
