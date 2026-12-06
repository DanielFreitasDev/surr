---
name: A value computed in the getter never reaches the disk through the draft
description: cloudProvider comes from provider itself when it is not stored; the window read that computation, saw no change and did not save, and anyone who went through Local came back on Groq. Found in the 0.8 review, before the release.
type: project
category: bug
date: 2026-12-03
---
If the getter of a `surrrc` key computes the default from another key, the
settings window's draft reads the computed value as "the stored one", sees no
change and never writes. When the source key changes, the computation changes
with it, and the value is lost. Whoever needs the memory writes it in the
source's setter.

**Problem/Context:** in 0.8, `Settings::cloudProvider()` returned
`provider()` when it was not `local`, for people coming from 0.7 with no
`Transcription/cloudProvider` stored. In the window, with `provider=cepify`,
clicking Local and applying wrote `provider=local` and nothing else: the
draft's `cloudProvider` (read from disk: "cepify") was equal to the "stored"
one. Afterwards, with no key and `provider=local`, the getter fell back to the
`groq` default, and going back to the Cloud sent dictation to Groq, not to the
own server.

**Why it matters:** the defect only appears in the sequence Cloud → Local →
apply → reopen → Cloud, and the test that called `setCloudProvider` before
checking did not see it. It comes out as "surr switched my provider by itself".

**How to apply:** a value that must survive a change of the source key is
written in the source's setter (`setProvider("local")` stores the previous
provider in `cloudProvider`). The test starts from the `surrrc` as the previous
version left it, written by hand, and rereads from disk with another `Settings`.

**Evidence:** clean-context review of 0.8 (2026-12-03);
`CloudSetupTest::localKeepsTheCloudProviderOnDisk` (red without the fix);
`Settings::setProvider` in `src/platform/Settings.cpp`.
